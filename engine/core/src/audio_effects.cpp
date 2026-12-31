#include <retroforge/engine/audio_effects.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace retroforge::engine {
namespace {

// Freeverb's line lengths, in frames at 44.1 kHz.
constexpr std::array<int, 4> comb_lengths{1116, 1188, 1277, 1356};
constexpr std::array<int, 2> allpass_lengths{556, 441};

// Written so that NaN fails.
bool within(float value, float low, float high) { return value >= low && value <= high; }

// Keeps decaying tails out of the slow denormal range.
float flush(float value) { return std::abs(value) < 1.0e-15F ? 0.0F : value; }

} // namespace

core::Result<void> validate_bus_effects(const BusEffects& effects)
{
    const auto frequency = [](float hz) { return hz == 0.0F || within(hz, 10.0F, 20000.0F); };
    if (within(effects.drive, 0.0F, 1.0F) && effects.bits >= 0 && effects.bits <= 16 &&
        effects.downsample >= 1 && effects.downsample <= 64 &&
        frequency(effects.lowpass_hz) && frequency(effects.highpass_hz) &&
        within(effects.delay_ms, 1.0F, 1000.0F) &&
        within(effects.delay_feedback, 0.0F, 0.9F) && within(effects.delay_mix, 0.0F, 1.0F) &&
        within(effects.reverb_size, 0.0F, 1.0F) && within(effects.reverb_mix, 0.0F, 1.0F)) {
        return core::Result<void>::success();
    }
    return core::Result<void>::failure({core::ErrorCategory::invalid_argument,
        "audio.effects", "An audio effect parameter is out of range."});
}

BusProcessor::BusProcessor(int sample_rate, int channels)
    : rate_(sample_rate), channels_(static_cast<std::size_t>(channels))
{
    const auto line = [sample_rate](int length) {
        return Line{std::vector<float>(static_cast<std::size_t>(
            std::max(1LL, static_cast<long long>(length) * sample_rate / 44100))), 0};
    };
    for (auto& channel : channels_) {
        channel.delay.data.resize(static_cast<std::size_t>(sample_rate)); // One second.
        for (std::size_t i = 0; i < comb_lengths.size(); ++i) {
            channel.combs[i] = line(comb_lengths[i]);
        }
        for (std::size_t i = 0; i < allpass_lengths.size(); ++i) {
            channel.allpasses[i] = line(allpass_lengths[i]);
        }
    }
}

// An effect that is switched on starts with no history.
void BusProcessor::set(const BusEffects& effects) noexcept
{
    const bool delay = effects_.delay_mix == 0.0F && effects.delay_mix > 0.0F;
    const bool reverb = effects_.reverb_mix == 0.0F && effects.reverb_mix > 0.0F;
    for (auto& channel : channels_) {
        if (effects_.lowpass_hz == 0.0F) channel.low = 0.0F;
        if (effects_.highpass_hz == 0.0F) channel.high = 0.0F;
        if (delay) std::fill(channel.delay.data.begin(), channel.delay.data.end(), 0.0F);
        if (reverb) {
            for (auto& comb : channel.combs) std::fill(comb.data.begin(), comb.data.end(), 0.0F);
            for (auto& pass : channel.allpasses) {
                std::fill(pass.data.begin(), pass.data.end(), 0.0F);
            }
        }
    }
    if (effects.downsample != effects_.downsample) hold_ = 0;
    effects_ = effects;
    active_ = effects.drive > 0.0F || effects.bits > 0 || effects.downsample > 1 ||
        effects.lowpass_hz > 0.0F || effects.highpass_hz > 0.0F ||
        effects.delay_mix > 0.0F || effects.reverb_mix > 0.0F;
}

float BusProcessor::reverb(Channel& channel, float input) const noexcept
{
    const float feedback = 0.7F + 0.28F * effects_.reverb_size;
    float wet = 0.0F;
    for (auto& comb : channel.combs) {
        const float out = comb.data[comb.at];
        comb.data[comb.at] = flush(input + out * feedback);
        comb.at = (comb.at + 1) % comb.data.size();
        wet += out * 0.25F;
    }
    for (auto& pass : channel.allpasses) {
        const float old = pass.data[pass.at];
        pass.data[pass.at] = flush(wet + old * 0.5F);
        pass.at = (pass.at + 1) % pass.data.size();
        wet = old - wet;
    }
    return wet;
}

void BusProcessor::process(std::span<float> samples) noexcept
{
    const auto coefficient = [this](float hz) {
        return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * hz / rate_));
    };
    const float low = coefficient(effects_.lowpass_hz);
    const float high = coefficient(effects_.highpass_hz);
    const float push = 1.0F + 20.0F * effects_.drive;
    const float full = std::tanh(push);
    const float levels = effects_.bits > 0 ? std::ldexp(1.0F, effects_.bits - 1) : 0.0F;
    const auto delay = std::max<std::size_t>(1,
        static_cast<std::size_t>(effects_.delay_ms * static_cast<float>(rate_) / 1000.0F));

    for (std::size_t at = 0; at < samples.size(); at += channels_.size()) {
        const bool take = hold_ == 0;
        hold_ = (take ? effects_.downsample : hold_) - 1;
        for (std::size_t i = 0; i < channels_.size(); ++i) {
            Channel& channel = channels_[i];
            float value = samples[at + i];
            if (effects_.drive > 0.0F) value = std::tanh(value * push) / full;
            if (levels > 0.0F) value = std::round(value * levels) / levels;
            if (take) channel.held = value;
            if (effects_.downsample > 1) value = channel.held;
            if (effects_.lowpass_hz > 0.0F) {
                channel.low = flush(channel.low + low * (value - channel.low));
                value = channel.low;
            }
            if (effects_.highpass_hz > 0.0F) {
                channel.high = flush(channel.high + high * (value - channel.high));
                value -= channel.high;
            }
            if (effects_.delay_mix > 0.0F) {
                auto& line = channel.delay;
                const auto size = line.data.size();
                const float echo = line.data[(line.at + size - std::min(delay, size)) % size];
                line.data[line.at] = flush(value + echo * effects_.delay_feedback);
                line.at = (line.at + 1) % size;
                value += echo * effects_.delay_mix;
            }
            if (effects_.reverb_mix > 0.0F) {
                value += reverb(channel, value) * effects_.reverb_mix;
            }
            samples[at + i] = value;
        }
    }
}

} // namespace retroforge::engine
