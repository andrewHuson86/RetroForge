#pragma once

#include <retroforge/core/synth_definition.hpp>

#include <cstdint>

namespace retroforge::engine {

struct SynthNote {
    float frequency{440.0F};    // Hz, before the instrument's tuning.
    std::uint32_t gate_ms{150}; // 1 to 10000; the release follows.
    float slide_semitones{};    // -48 to 48, reached at the end of the gate.
};

// Equal temperament, MIDI numbering: 69 is A4 = 440 Hz.
[[nodiscard]] float note_frequency(std::uint32_t note) noexcept;

// The note a sound effect plays.
[[nodiscard]] SynthNote effect_note(const core::SoundEffectData& effect) noexcept;

// One note of one instrument, produced a sample at a time. Never allocates.
// The arguments of start() must already be valid.
class SynthVoice {
public:
    void start(const core::InstrumentData& instrument, const SynthNote& note,
               int sample_rate) noexcept;
    // A note that sounds until release(), with no slide.
    void hold(const core::InstrumentData& instrument, float frequency,
              int sample_rate) noexcept;
    // Ends the gate of a held note here. Ignored for any other note.
    void release() noexcept;
    void restart() noexcept;
    // Mono, -1 to 1. Zero once finished. pitch scales the frequency only.
    [[nodiscard]] float next(double pitch = 1.0) noexcept;
    [[nodiscard]] bool finished() const noexcept { return frame_ >= length_; }

private:
    [[nodiscard]] double held_level(double seconds) const noexcept;
    [[nodiscard]] float draw_noise() noexcept;

    core::InstrumentData instrument_{};
    SynthNote note_{};
    int rate_{48000};
    std::uint64_t frame_{};
    std::uint64_t length_{};
    double gate_{};        // In seconds.
    double phase_{};       // In cycles.
    double noise_phase_{};
    std::uint32_t random_{1};
    float noise_{};
};

} // namespace retroforge::engine
