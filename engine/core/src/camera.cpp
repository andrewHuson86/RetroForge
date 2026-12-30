#include <retroforge/engine/camera.hpp>

#include <algorithm>
#include <cmath>

namespace retroforge::engine {
namespace {

float clamp_axis(float center, int size, int start, int length) noexcept
{
    const float low = static_cast<float>(start) + static_cast<float>(size) / 2.0F;
    const float high = static_cast<float>(start) + static_cast<float>(length) -
                       static_cast<float>(size) / 2.0F;
    if (low > high) {
        return static_cast<float>(start) + static_cast<float>(length) / 2.0F;
    }
    return std::clamp(center, low, high);
}

int rounded(float value) noexcept
{
    return static_cast<int>(std::lround(value));
}

// Rounds the edges rather than the size, so adjoining areas leave no gap.
core::RectI pixels(const core::RectF& area, core::Vec2i screen) noexcept
{
    const float width = static_cast<float>(screen.x);
    const float height = static_cast<float>(screen.y);
    const int x = rounded(area.x * width);
    const int y = rounded(area.y * height);
    return {x, y, rounded((area.x + area.width) * width) - x,
            rounded((area.y + area.height) * height) - y};
}

} // namespace

void Camera::set_size(core::Vec2i size) noexcept
{
    size_ = {std::max(size.x, 0), std::max(size.y, 0)};
}

void Camera::set_bounds(std::optional<core::RectI> bounds) noexcept
{
    if (bounds && (bounds->width <= 0 || bounds->height <= 0)) {
        bounds.reset();
    }
    bounds_ = bounds;
}

void Camera::snap(core::Vec2f center) noexcept
{
    center_ = center;
    duration_ = {};
}

void Camera::start_transition(std::chrono::nanoseconds duration) noexcept
{
    start_ = center();
    duration_ = std::max(duration, std::chrono::nanoseconds{0});
    passed_ = {};
}

void Camera::update(std::optional<core::Vec2f> target, std::chrono::nanoseconds elapsed) noexcept
{
    if (!target) {
        return;
    }
    const core::Vec2f goal = clamped(*target);
    if (!in_transition()) {
        center_ = goal;
        return;
    }
    passed_ += std::max(elapsed, std::chrono::nanoseconds{0});
    if (passed_ >= duration_) {
        snap(goal);
        return;
    }
    const float t = static_cast<float>(passed_.count()) / static_cast<float>(duration_.count());
    center_ = start_ + (goal - start_) * t;
}

core::Vec2f Camera::clamped(core::Vec2f center) const noexcept
{
    if (!bounds_) {
        return center;
    }
    return {clamp_axis(center.x, size_.x, bounds_->x, bounds_->width),
            clamp_axis(center.y, size_.y, bounds_->y, bounds_->height)};
}

core::RectI Camera::view() const noexcept
{
    const core::Vec2f middle = center();
    return {rounded(middle.x - static_cast<float>(size_.x) / 2.0F),
            rounded(middle.y - static_cast<float>(size_.y) / 2.0F), size_.x, size_.y};
}

SplitLayout split_layout(SplitDirection direction) noexcept
{
    if (direction == SplitDirection::horizontal) {
        return {{{0.0F, 0.0F, 1.0F, 0.5F}, {0.0F, 0.5F, 1.0F, 0.5F}}};
    }
    return {{{0.0F, 0.0F, 0.5F, 1.0F}, {0.5F, 0.0F, 0.5F, 1.0F}}};
}

core::Result<void> SplitScreen::set_layout(const SplitLayout& layout)
{
    // Written so that NaN fails.
    const auto on_screen = [this](const core::RectF& r) {
        if (!(r.x >= 0.0F && r.y >= 0.0F && r.width > 0.0F && r.height > 0.0F &&
              r.x + r.width <= 1.0F && r.y + r.height <= 1.0F)) {
            return false;
        }
        const core::RectI area = pixels(r, screen_);
        return area.width > 0 && area.height > 0;
    };
    if (!on_screen(layout[0]) || !on_screen(layout[1]) ||
        pixels(layout[0], screen_).intersects(pixels(layout[1], screen_))) {
        return core::Result<void>::failure(
            {core::ErrorCategory::invalid_argument, "camera.invalid_layout",
             "Split areas must lie on the screen and not overlap."});
    }
    layout_ = layout;
    resize();
    return core::Result<void>::success();
}

void SplitScreen::set_bounds(std::optional<core::RectI> bounds) noexcept
{
    bounds_ = bounds;
    for (auto& [player, slot] : slots_) {
        slot.camera.set_bounds(bounds_);
    }
}

void SplitScreen::update(const PlayerManager& players,
                         const CompanionController::Position& position,
                         std::chrono::nanoseconds elapsed)
{
    const auto active = players.players();
    std::erase_if(slots_, [&players](const auto& entry) {
        return !players.input_player(entry.first);
    });
    for (const PlayerId player : active) {
        const auto [slot, added] = slots_.try_emplace(player);
        if (added) {
            slot->second.camera.set_bounds(bounds_);
        }
    }
    resize();

    for (auto& [player, slot] : slots_) {
        const Character* character = players.character_of(player);
        const auto target = character != nullptr && position
            ? position(character->instance_id())
            : std::optional<core::Vec2f>{};
        if (!target) {
            continue;
        }
        if (!slot.followed) {
            slot.camera.snap(*target);
        } else if (*slot.followed != character->instance_id()) {
            slot.camera.start_transition(switch_duration_);
        }
        slot.followed = character->instance_id();
        slot.camera.update(target, elapsed);
    }
}

std::vector<PlayerView> SplitScreen::views() const
{
    std::vector<PlayerView> result;
    std::size_t index = 0;
    for (const auto& [player, slot] : slots_) {
        result.push_back({player, area(index++), slot.camera.view()});
    }
    return result;
}

const Camera* SplitScreen::camera(PlayerId player) const noexcept
{
    const auto slot = slots_.find(player);
    return slot == slots_.end() ? nullptr : &slot->second.camera;
}

core::RectI SplitScreen::area(std::size_t index) const noexcept
{
    if (slots_.size() < 2) {
        return {0, 0, screen_.x, screen_.y};
    }
    return pixels(layout_[index], screen_);
}

void SplitScreen::resize() noexcept
{
    std::size_t index = 0;
    for (auto& [player, slot] : slots_) {
        const core::RectI screen_area = area(index++);
        slot.camera.set_size({screen_area.width, screen_area.height});
    }
}

} // namespace retroforge::engine
