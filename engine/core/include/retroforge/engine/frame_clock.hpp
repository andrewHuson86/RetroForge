#pragma once

#include <chrono>

namespace retroforge::engine {

struct FrameClockConfig {
    std::chrono::nanoseconds step{1'000'000'000 / 60};
    int max_steps_per_frame{5};
};

// Converts variable frame durations into a whole number of fixed simulation
// steps. Non-positive config values fall back to the defaults.
class FixedStepClock {
public:
    explicit FixedStepClock(FrameClockConfig config = {}) noexcept;

    // Adds elapsed time and returns the number of steps to simulate now.
    // Whole steps beyond the cap are dropped, so a stall is not replayed.
    [[nodiscard]] int advance(std::chrono::nanoseconds elapsed) noexcept;
    void reset() noexcept;

    [[nodiscard]] std::chrono::nanoseconds step() const noexcept;

private:
    FrameClockConfig config_;
    std::chrono::nanoseconds accumulated_{};
};

} // namespace retroforge::engine
