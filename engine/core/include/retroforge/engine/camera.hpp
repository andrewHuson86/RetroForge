#pragma once

#include <retroforge/engine/player_manager.hpp>

#include <array>
#include <chrono>
#include <map>
#include <optional>
#include <vector>

namespace retroforge::engine {

// A view onto the world, in world pixels. It reads the world only through the
// target it is given.
class Camera {
public:
    // The size of the visible area. Negative values count as zero.
    void set_size(core::Vec2i size) noexcept;
    // The view stays inside bounds. On an axis where the bounds are smaller
    // than the view, it is centred on them. Empty bounds remove the limit.
    void set_bounds(std::optional<core::RectI> bounds) noexcept;

    // Moves at once, ending any transition.
    void snap(core::Vec2f center) noexcept;
    // Over duration, moves from here to wherever the target then is. A
    // duration that is not positive cancels.
    void start_transition(std::chrono::nanoseconds duration) noexcept;
    [[nodiscard]] bool in_transition() const noexcept { return duration_.count() > 0; }

    // Follows the target. Without one the camera stays and a transition waits.
    void update(std::optional<core::Vec2f> target, std::chrono::nanoseconds elapsed) noexcept;

    [[nodiscard]] core::Vec2f center() const noexcept { return clamped(center_); }
    [[nodiscard]] core::RectI view() const noexcept;

private:
    [[nodiscard]] core::Vec2f clamped(core::Vec2f center) const noexcept;

    core::Vec2i size_{};
    std::optional<core::RectI> bounds_;
    core::Vec2f center_{};
    core::Vec2f start_{};
    std::chrono::nanoseconds duration_{};
    std::chrono::nanoseconds passed_{};
};

// Named for the dividing line: horizontal puts the first view above the second,
// vertical puts it to the left.
enum class SplitDirection { horizontal, vertical };

// The screen areas of two views, as fractions of the screen.
using SplitLayout = std::array<core::RectF, 2>;

[[nodiscard]] SplitLayout split_layout(SplitDirection direction) noexcept;

// What to draw for one player: the world area view, at the screen area.
struct PlayerView {
    PlayerId player{};
    core::RectI area;
    core::RectI view;
};

// One camera for each human player. One player has the whole screen; two have
// the layout's areas, in player ID order. Not thread safe.
class SplitScreen {
public:
    // Switching a player's character takes switch_duration.
    explicit SplitScreen(core::Vec2i screen,
                         std::chrono::nanoseconds switch_duration = std::chrono::milliseconds{300})
        : screen_(screen), switch_duration_(switch_duration) {}

    void set_direction(SplitDirection direction) noexcept { layout_ = split_layout(direction); }
    // Areas must lie on the screen, cover at least one pixel and not overlap.
    // On failure nothing changes.
    [[nodiscard]] core::Result<void> set_layout(const SplitLayout& layout);
    void set_bounds(std::optional<core::RectI> bounds) noexcept;

    // Adds and removes cameras to match the players, then moves each towards
    // its player's character. A new camera starts on it. A camera whose player
    // has no character, or one without a position, stays where it is.
    void update(const PlayerManager& players, const CompanionController::Position& position,
                std::chrono::nanoseconds elapsed);

    // As of the last update or layout change. Empty without players.
    [[nodiscard]] std::vector<PlayerView> views() const;
    // Null for a player without a camera. The pointer lasts until the player's
    // camera is removed.
    [[nodiscard]] const Camera* camera(PlayerId player) const noexcept;

private:
    struct Slot {
        Camera camera;
        std::optional<core::AssetId> followed;
    };

    [[nodiscard]] core::RectI area(std::size_t index) const noexcept;
    void resize() noexcept;

    core::Vec2i screen_;
    std::chrono::nanoseconds switch_duration_;
    SplitLayout layout_{split_layout(SplitDirection::vertical)};
    std::optional<core::RectI> bounds_;
    std::map<PlayerId, Slot> slots_;
};

} // namespace retroforge::engine
