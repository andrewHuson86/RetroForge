#include <retroforge/engine/synth.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace retroforge::engine {
namespace {

// Noise takes this many values in each cycle of the note.
constexpr double noise_steps = 16.0;
constexpr auto unreleased = std::numeric_limits<std::uint64_t>::max();

} // namespace

float note_frequency(std::uint32_t note) noexcept
{
    return static_cast<float>(440.0 * std::pow(2.0, (static_cast<double>(note) - 69.0) / 12.0));
}

SynthNote effect_note(const core::SoundEffectData& effect) noexcept
{
    return {note_frequency(effect.note), effect.duration_ms, effect.slide_semitones};
}

void SynthVoice::start(const core::InstrumentData& instrument, const SynthNote& note,
                       int sample_rate) noexcept
{
    instrument_ = instrument;
    note_ = note;
    rate_ = sample_rate;
    gate_ = note.gate_ms / 1000.0;
    length_ = (std::uint64_t{note.gate_ms} + instrument.release_ms) *
        static_cast<std::uint64_t>(sample_rate) / 1000;
    restart();
}

void SynthVoice::hold(const core::InstrumentData& instrument, float frequency,
                      int sample_rate) noexcept
{
    start(instrument, {frequency, 1, 0.0F}, sample_rate);
    gate_ = std::numeric_limits<double>::infinity();
    length_ = unreleased;
}

void SynthVoice::release() noexcept
{
    if (length_ != unreleased) return;
    gate_ = static_cast<double>(frame_) / rate_;
    length_ = frame_ + std::uint64_t{instrument_.release_ms} *
        static_cast<std::uint64_t>(rate_) / 1000;
}

void SynthVoice::restart() noexcept
{
    frame_ = 0;
    phase_ = 0.0;
    noise_phase_ = 0.0;
    // Xorshift stays at zero forever, so zero needs a substitute.
    random_ = instrument_.noise_seed != 0 ? instrument_.noise_seed : 0x9E3779B9U;
    noise_ = draw_noise();
}

float SynthVoice::draw_noise() noexcept
{
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return static_cast<float>(random_ >> 8) / 8388608.0F - 1.0F;
}

// The envelope while the note is held.
double SynthVoice::held_level(double seconds) const noexcept
{
    const double attack = instrument_.attack_ms / 1000.0;
    const double decay = instrument_.decay_ms / 1000.0;
    if (seconds < attack) return seconds / attack;
    if (seconds < attack + decay) {
        return 1.0 - (1.0 - instrument_.sustain) * (seconds - attack) / decay;
    }
    return instrument_.sustain;
}

float SynthVoice::next(double pitch) noexcept
{
    if (finished()) return 0.0F;
    const double seconds = static_cast<double>(frame_) / rate_;
    double level = held_level(std::min(seconds, gate_));
    if (seconds > gate_) {
        // length_ ends the note, so the release time is above zero here.
        level *= std::max(0.0, 1.0 - (seconds - gate_) / (instrument_.release_ms / 1000.0));
    }

    double value = 0.0;
    switch (instrument_.waveform) {
    case core::Waveform::pulse: value = phase_ < instrument_.pulse_duty ? 1.0 : -1.0; break;
    case core::Waveform::triangle: value = 1.0 - 4.0 * std::abs(phase_ - 0.5); break;
    case core::Waveform::sawtooth: value = 2.0 * phase_ - 1.0; break;
    case core::Waveform::sine: value = std::sin(2.0 * std::numbers::pi * phase_); break;
    case core::Waveform::noise: value = noise_; break;
    }

    double cents = instrument_.tune_cents +
        100.0 * note_.slide_semitones * std::min(1.0, seconds / gate_);
    cents += instrument_.vibrato_cents *
        std::sin(2.0 * std::numbers::pi * instrument_.vibrato_hz * seconds);
    const double step =
        std::min(0.5, note_.frequency * pitch * std::pow(2.0, cents / 1200.0) / rate_);
    phase_ += step;
    phase_ -= std::floor(phase_);
    noise_phase_ += std::min(1.0, step * noise_steps);
    if (noise_phase_ >= 1.0) {
        noise_phase_ -= 1.0;
        noise_ = draw_noise();
    }
    ++frame_;
    return static_cast<float>(value * level) * instrument_.volume;
}

} // namespace retroforge::engine
