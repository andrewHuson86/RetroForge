#pragma once

// Effects on one mixer bus. AudioProcessor runs them on the audio thread.

#include <retroforge/core/result.hpp>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace retroforge::engine {

// Applied in this order. The defaults turn every effect off.
struct BusEffects {
    float drive{};          // Distortion, 0 (off) to 1.
    int bits{};             // Bit depth, 1 to 16; 0 is off.
    int downsample{1};      // Holds each frame this many times, 1 (off) to 64.
    float lowpass_hz{};     // 10 to 20000; 0 is off.
    float highpass_hz{};    // 10 to 20000; 0 is off.
    float delay_ms{250.0F}; // 1 to 1000.
    float delay_feedback{}; // 0 to 0.9.
    float delay_mix{};      // 0 (off) to 1.
    float reverb_size{0.5F};// 0 to 1.
    float reverb_mix{};     // 0 (off) to 1.

    friend bool operator==(const BusEffects&, const BusEffects&) = default;
};

[[nodiscard]] core::Result<void> validate_bus_effects(const BusEffects& effects);

// Allocates only when constructed.
class BusProcessor {
public:
    BusProcessor(int sample_rate, int channels);
    // The effects must be valid.
    void set(const BusEffects& effects) noexcept;
    [[nodiscard]] bool active() const noexcept { return active_; }
    // Processes whole interleaved frames in place.
    void process(std::span<float> samples) noexcept;

private:
    struct Line {
        std::vector<float> data;
        std::size_t at{};
    };
    struct Channel {
        float low{};
        float high{};
        float held{};
        Line delay;
        std::array<Line, 4> combs;
        std::array<Line, 2> allpasses;
    };

    [[nodiscard]] float reverb(Channel& channel, float input) const noexcept;

    int rate_{};
    BusEffects effects_{};
    bool active_{};
    int hold_{}; // Frames left before the next held value.
    std::vector<Channel> channels_;
};

} // namespace retroforge::engine
