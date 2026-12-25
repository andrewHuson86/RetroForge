#include <retroforge/engine/movement.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace retroforge::engine {
namespace {

// Zero for a negative or non-finite value.
[[nodiscard]] float non_negative(float value) noexcept {
    return std::isfinite(value) && value > 0.0F ? value : 0.0F;
}

// A unit vector along an allowed direction, or zero.
[[nodiscard]] core::Vec2f heading(core::Vec2f wanted, MovementDirections directions) noexcept {
    if (!std::isfinite(wanted.x) || !std::isfinite(wanted.y)) return {};
    const float x = std::abs(wanted.x);
    const float y = std::abs(wanted.y);
    if (x == 0.0F && y == 0.0F) return {};
    const float sign_x = std::copysign(1.0F, wanted.x);
    const float sign_y = std::copysign(1.0F, wanted.y);
    if (directions == MovementDirections::eight) {
        constexpr float tan_22_5 = 0.41421356F; // Half of a 45 degree sector.
        if (std::min(x, y) > std::max(x, y) * tan_22_5) {
            constexpr float diagonal = 0.70710678F;
            return {sign_x * diagonal, sign_y * diagonal};
        }
    }
    // A tie in four directions goes to horizontal.
    return x >= y ? core::Vec2f{sign_x, 0.0F} : core::Vec2f{0.0F, sign_y};
}

// current moved towards target by at most change; a change of 0 is instant.
[[nodiscard]] core::Vec2f approach(core::Vec2f current, core::Vec2f target,
                                   float change) noexcept {
    const auto difference = target - current;
    const float distance = std::hypot(difference.x, difference.y);
    if (change <= 0.0F || distance <= change) return target;
    return current + difference * (change / distance);
}

} // namespace

void MovementSystem::add_modifier(std::shared_ptr<const MovementModifier> modifier) {
    if (modifier) modifiers_.push_back(std::move(modifier));
}

void MovementSystem::step(std::chrono::nanoseconds elapsed) {
    if (elapsed <= std::chrono::nanoseconds::zero()) return;
    const float seconds = std::chrono::duration<float>(elapsed).count();

    for (const auto id : entities_.ids()) {
        const Entity* entity = entities_.find(id);
        if (!entity || !entity->active || entity->destroy_requested) continue;
        auto* transform = components_.find<TransformComponent>(id);
        auto* movement = components_.find<MovementComponent>(id);
        if (!transform || !movement) continue;

        MovementParameters parameters{movement->speed, movement->acceleration,
                                      movement->deceleration, movement->capabilities};
        for (const auto& modifier : modifiers_) modifier->modify(id, *movement, parameters);

        auto& velocity = movement->velocity;
        if ((parameters.capabilities & movement_capability::walk) == 0) {
            velocity = {};
        } else {
            const auto direction = heading(movement->command.direction, movement->directions);
            const auto target = direction * non_negative(parameters.speed);
            // Four directions never drift diagonally while turning.
            if (movement->directions == MovementDirections::four) {
                if (target.x != 0.0F) velocity.y = 0.0F;
                if (target.y != 0.0F) velocity.x = 0.0F;
            }
            const float rate = target == core::Vec2f{} ? parameters.deceleration
                                                       : parameters.acceleration;
            velocity = approach(velocity, target, non_negative(rate) * seconds);
        }

        const bool wanted = velocity != core::Vec2f{};
        const auto before = transform->position;
        if (move_axis(id, *transform, velocity.x * seconds, &core::Vec2f::x)) velocity.x = 0.0F;
        if (move_axis(id, *transform, velocity.y * seconds, &core::Vec2f::y)) velocity.y = 0.0F;

        movement->state = transform->position != before ? MovementState::moving
                          : wanted                      ? MovementState::blocked
                                                        : MovementState::idle;
    }
}

bool MovementSystem::move_axis(core::EntityId id, TransformComponent& transform, float delta,
                               float core::Vec2f::*axis) const {
    const float start = transform.position.*axis;
    float end = start + delta;
    if (end == start || !std::isfinite(end)) return false;
    const bool forward = delta > 0.0F;

    // Sweep one pixel further than needed: start + delta is rounded, and must
    // not end inside a solid that the exact sum would only touch.
    core::Vec2f reach{};
    reach.*axis = delta + (forward ? 1.0F : -1.0F);
    const auto hits = collisions_.sweep(id, reach);

    bool blocked = false;
    const auto* own = components_.find<ColliderComponent>(id);
    for (const auto& hit : hits) {
        if (hit.kind != CollisionKind::solid) continue;
        const auto* other = components_.find<ColliderComponent>(hit.entity);
        const auto position = components_.find<TransformComponent>(hit.entity)->position;
        const core::BoundingBox box{other->bounds.minimum + position,
                                    other->bounds.maximum + position};
        const core::BoundingBox mine{own->bounds.minimum + transform.position,
                                     own->bounds.maximum + transform.position};
        // Only a move on this axis has changed mine, and it ends outside.
        if (mine.intersects(box)) continue;

        const float offset = forward ? own->bounds.maximum.*axis : own->bounds.minimum.*axis;
        const float edge = forward ? box.minimum.*axis : box.maximum.*axis;
        const float away = forward ? -std::numeric_limits<float>::infinity()
                                   : std::numeric_limits<float>::infinity();
        // The position in contact, rounded so that the boxes do not overlap.
        float contact = edge - offset;
        const float ulp = std::nextafter(std::abs(edge), std::numeric_limits<float>::infinity()) -
                          std::abs(edge);
        while (forward ? contact + offset > edge : contact + offset < edge) {
            const float next = std::nextafter(contact, away);
            contact = forward ? std::min(next, contact - ulp) : std::max(next, contact + ulp);
        }
        if (forward ? contact < end : contact > end) {
            end = forward ? std::max(contact, start) : std::min(contact, start);
            blocked = true;
        }
    }
    transform.position.*axis = end;
    return blocked;
}

} // namespace retroforge::engine
