#include <retroforge/engine/animation.hpp>

#include <algorithm>
#include <utility>

namespace retroforge::engine {
namespace {

using std::chrono::nanoseconds;
using Events = std::vector<AnimationEvent>;

core::Result<Events> failure(core::Error error)
{
    return core::Result<Events>::failure(std::move(error));
}

nanoseconds frame_time(const core::AnimationFrame& frame) noexcept
{
    return std::chrono::milliseconds{frame.duration_ms};
}

} // namespace

AnimationController::AnimationController(AnimationController&& other) noexcept
    : animation_(std::move(other.animation_)),
      order_(std::move(other.order_)),
      cycle_(other.cycle_),
      spent_(other.spent_),
      position_(other.position_),
      state_(std::exchange(other.state_, AnimationState::stopped))
{
}

AnimationController& AnimationController::operator=(AnimationController&& other) noexcept
{
    if (this != &other) {
        animation_ = std::move(other.animation_);
        order_ = std::move(other.order_);
        cycle_ = other.cycle_;
        spent_ = other.spent_;
        position_ = other.position_;
        state_ = std::exchange(other.state_, AnimationState::stopped);
    }
    return *this;
}

core::Result<Events> AnimationController::start(
    std::shared_ptr<const core::AnimationDefinition> animation)
{
    if (!animation) {
        return failure({core::ErrorCategory::invalid_argument, "animation.missing",
                        "No animation was supplied."});
    }
    if (const auto valid = animation->validate(); !valid) {
        return failure(valid.error());
    }

    const core::AnimationData& data = animation->data();
    const std::size_t count = data.frames.size();
    std::vector<std::size_t> order;
    for (std::size_t index = 0; index < count; ++index) {
        order.push_back(data.direction == core::PlaybackDirection::reverse
                            ? count - 1 - index : index);
    }
    if (data.direction == core::PlaybackDirection::ping_pong && count > 1) {
        // A loop leaves frame 0 to the start of the next cycle.
        const std::size_t lowest = data.loop ? 1 : 0;
        for (std::size_t index = count - 1; index > lowest; --index) {
            order.push_back(index - 1);
        }
    }

    nanoseconds cycle{};
    for (const std::size_t index : order) {
        const nanoseconds time = frame_time(data.frames[index]);
        if (time > nanoseconds::max() - cycle) {
            return failure({core::ErrorCategory::invalid_argument, "animation.too_long",
                            "The animation is too long to play."});
        }
        cycle += time;
    }

    animation_ = std::move(animation);
    order_ = std::move(order);
    cycle_ = cycle;
    return core::Result<Events>::success(restart());
}

core::Result<Events> AnimationController::change(
    std::shared_ptr<const core::AnimationDefinition> animation)
{
    if (animation && animation == animation_ && state_ != AnimationState::stopped) {
        return core::Result<Events>::success({});
    }
    return start(std::move(animation));
}

Events AnimationController::restart()
{
    Events events;
    if (animation_) {
        state_ = AnimationState::playing;
        spent_ = nanoseconds::zero();
        enter(0, events);
    }
    return events;
}

void AnimationController::stop() noexcept
{
    state_ = AnimationState::stopped;
}

void AnimationController::pause() noexcept
{
    if (state_ == AnimationState::playing) {
        state_ = AnimationState::paused;
    }
}

void AnimationController::resume() noexcept
{
    if (state_ == AnimationState::paused) {
        state_ = AnimationState::playing;
    }
}

AnimationUpdate AnimationController::update(nanoseconds elapsed)
{
    AnimationUpdate result;
    if (state_ != AnimationState::playing || elapsed <= nanoseconds::zero()) {
        return result;
    }
    const bool loop = animation_->data().loop;
    if (loop) {
        // A whole cycle returns to the same position and time within the frame.
        const auto cycles = elapsed / cycle_;
        const auto replayed = static_cast<decltype(cycles)>(
            std::max<std::size_t>(1, max_frames_per_update / order_.size()));
        if (cycles > replayed) {
            result.skipped_cycles = static_cast<std::uint64_t>(cycles - replayed);
            elapsed -= cycle_ * (cycles - replayed);
        }
    }

    // Compares against the time left, so that adding cannot overflow.
    while (elapsed >= duration() - spent_) {
        elapsed -= duration() - spent_;
        spent_ = nanoseconds::zero();
        if (position_ + 1 < order_.size()) {
            enter(position_ + 1, result.events);
        } else if (loop) {
            enter(0, result.events);
        } else {
            state_ = AnimationState::finished;
            result.finished = true;
            return result;
        }
    }
    spent_ += elapsed;
    return result;
}

std::optional<std::size_t> AnimationController::frame_index() const noexcept
{
    if (state_ == AnimationState::stopped) {
        return std::nullopt;
    }
    if (state_ == AnimationState::finished) {
        switch (animation_->data().completion) {
        case core::CompletionBehavior::hide:
            return std::nullopt;
        case core::CompletionBehavior::return_to_first_frame:
            return order_.front();
        case core::CompletionBehavior::hold_last_frame:
            break;
        }
    }
    return order_[position_];
}

std::optional<core::AssetId> AnimationController::sprite_id() const noexcept
{
    const auto index = frame_index();
    if (!index) {
        return std::nullopt;
    }
    return animation_->data().frames[*index].sprite_id;
}

void AnimationController::enter(std::size_t position, Events& events)
{
    position_ = position;
    const std::size_t index = order_[position];
    for (const auto& name : animation_->data().frames[index].events) {
        events.push_back({index, name});
    }
}

nanoseconds AnimationController::duration() const noexcept
{
    return frame_time(animation_->data().frames[order_[position_]]);
}

} // namespace retroforge::engine
