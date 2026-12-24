#pragma once

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/core/result.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace retroforge::engine {

enum class AnimationState : std::uint8_t { stopped, playing, paused, finished };

// Raised when a frame is entered. frame indexes AnimationData::frames.
struct AnimationEvent {
    std::size_t frame{};
    std::string name;

    friend bool operator==(const AnimationEvent&, const AnimationEvent&) = default;
};

struct AnimationUpdate {
    std::vector<AnimationEvent> events; // In the order raised.
    bool finished{};                    // A one-shot finished in this update.
    // Whole loops passed over, without events, by a very large elapsed time.
    std::uint64_t skipped_cycles{};
};

// Plays one animation in simulation time. Feed it the fixed simulation step,
// not the rendering frame time.
//
// Ping-pong does not repeat the end frames. A looping ping-pong plays 0 1 2 1;
// a one-shot plays 0 1 2 1 0. A one-shot finishes when the duration of its last
// frame has elapsed; returning to the first frame then raises no events.
class AnimationController {
public:
    // A normal update replays every loop. One covering more events' worth of
    // loops than this skips the surplus, keeping the exact final position.
    static constexpr std::size_t max_frames_per_update = 1024;

    AnimationController() = default;
    AnimationController(const AnimationController&) = default;
    AnimationController& operator=(const AnimationController&) = default;
    // A moved-from controller is stopped with nothing selected.
    AnimationController(AnimationController&& other) noexcept;
    AnimationController& operator=(AnimationController&& other) noexcept;
    ~AnimationController() = default;

    // Plays the animation from its first frame and returns that frame's events.
    // On failure the controller is unchanged.
    [[nodiscard]] core::Result<std::vector<AnimationEvent>> start(
        std::shared_ptr<const core::AnimationDefinition> animation);
    // As start, but does nothing if this definition is already selected and not
    // stopped, so it can be called every step.
    [[nodiscard]] core::Result<std::vector<AnimationEvent>> change(
        std::shared_ptr<const core::AnimationDefinition> animation);
    // Plays the selected animation from its first frame, from any state.
    std::vector<AnimationEvent> restart();

    void stop() noexcept;   // Keeps the selection for restart.
    void pause() noexcept;  // Only while playing.
    void resume() noexcept; // Only while paused.

    // Does nothing unless playing. Non-positive times are ignored.
    AnimationUpdate update(std::chrono::nanoseconds elapsed);

    [[nodiscard]] AnimationState state() const noexcept { return state_; }
    // Index into AnimationData::frames. Empty when stopped or hidden.
    [[nodiscard]] std::optional<std::size_t> frame_index() const noexcept;
    [[nodiscard]] std::optional<core::AssetId> sprite_id() const noexcept;

private:
    void enter(std::size_t position, std::vector<AnimationEvent>& events);
    [[nodiscard]] std::chrono::nanoseconds duration() const noexcept;

    std::shared_ptr<const core::AnimationDefinition> animation_;
    std::vector<std::size_t> order_; // Frame indices of one playthrough.
    std::chrono::nanoseconds cycle_{};
    std::chrono::nanoseconds spent_{}; // Time spent in the current frame.
    std::size_t position_{};           // Index into order_.
    AnimationState state_{AnimationState::stopped};
};

} // namespace retroforge::engine
