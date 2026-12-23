#include <retroforge/engine/frame_clock.hpp>

#include <algorithm>

namespace retroforge::engine {

FixedStepClock::FixedStepClock(FrameClockConfig config) noexcept
    : config_(config)
{
    if (config_.step <= std::chrono::nanoseconds::zero()) {
        config_.step = FrameClockConfig{}.step;
    }
    if (config_.max_steps_per_frame <= 0) {
        config_.max_steps_per_frame = FrameClockConfig{}.max_steps_per_frame;
    }
}

int FixedStepClock::advance(std::chrono::nanoseconds elapsed) noexcept
{
    if (elapsed <= std::chrono::nanoseconds::zero()) {
        return 0;
    }

    // Split before adding so that very large durations cannot overflow.
    auto steps = elapsed / config_.step;
    accumulated_ += elapsed % config_.step;
    steps += accumulated_ / config_.step;
    accumulated_ %= config_.step;

    return static_cast<int>(std::min<decltype(steps)>(steps, config_.max_steps_per_frame));
}

void FixedStepClock::reset() noexcept
{
    accumulated_ = std::chrono::nanoseconds::zero();
}

std::chrono::nanoseconds FixedStepClock::step() const noexcept
{
    return config_.step;
}

} // namespace retroforge::engine
