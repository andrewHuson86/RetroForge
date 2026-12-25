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

[[nodiscard]] std::uint32_t required(MovementMode mode) noexcept {
    namespace capability = movement_capability;
    switch (mode) {
    case MovementMode::walking: return capability::walk;
    case MovementMode::running: return capability::walk | capability::run;
    case MovementMode::jumping: return capability::jump;
    case MovementMode::swimming: return capability::swim;
    case MovementMode::climbing: return capability::climb;
    case MovementMode::falling: break;
    }
    return 0;
}

[[nodiscard]] bool has(std::uint32_t capabilities, MovementMode mode) noexcept {
    return (capabilities & required(mode)) == required(mode);
}

[[nodiscard]] bool on_foot(MovementMode mode) noexcept {
    return mode == MovementMode::walking || mode == MovementMode::running;
}

[[nodiscard]] bool needs_area(MovementMode mode) noexcept {
    return mode == MovementMode::swimming || mode == MovementMode::climbing;
}

[[nodiscard]] float mode_speed(const MovementComponent& movement) noexcept {
    switch (movement.mode) {
    case MovementMode::walking: return movement.speed;
    case MovementMode::running: return movement.run_speed;
    case MovementMode::swimming: return movement.swim_speed;
    case MovementMode::climbing: return movement.climb_speed;
    case MovementMode::jumping:
    case MovementMode::falling: break;
    }
    return movement.air_speed;
}

[[nodiscard]] core::Result<void> fail(core::ErrorCategory category, const char* code,
                                      const char* message) {
    return core::Result<void>::failure({category, code, message});
}

[[nodiscard]] core::Result<void> not_found() {
    return fail(core::ErrorCategory::not_found, "movement.not_found",
                "The entity cannot move.");
}

[[nodiscard]] core::Result<void> reject(const char* code, const char* message) {
    return fail(core::ErrorCategory::invalid_argument, code, message);
}

} // namespace

MovementComponent* MovementSystem::mover(core::EntityId id) noexcept {
    const Entity* entity = entities_.find(id);
    if (!entity || entity->destroy_requested || !components_.find<TransformComponent>(id)) {
        return nullptr;
    }
    return components_.find<MovementComponent>(id);
}

MovementParameters MovementSystem::parameters_for(core::EntityId id,
                                                  const MovementComponent& movement) const {
    MovementParameters parameters{mode_speed(movement),   movement.acceleration,
                                  movement.deceleration,  movement.capabilities,
                                  movement.jump_speed,    movement.gravity,
                                  movement.max_fall_speed};
    for (const auto& modifier : modifiers_) modifier->modify(id, movement, parameters);
    // Multiplied in a fixed order, so the rounding does not depend on history.
    std::vector<float> scales;
    for (const auto& effect : movement.effects) {
        scales.push_back(non_negative(effect.speed_scale));
        parameters.capabilities &= ~effect.blocked_capabilities;
    }
    std::sort(scales.begin(), scales.end());
    for (const float scale : scales) parameters.speed *= scale;
    return parameters;
}

bool MovementSystem::in_area(core::EntityId id, MovementMode mode) const {
    const auto* transform = components_.find<TransformComponent>(id);
    const auto* own = components_.find<ColliderComponent>(id);
    if (!transform || !own) return false;
    const core::BoundingBox box{own->bounds.minimum + transform->position,
                                own->bounds.maximum + transform->position};
    for (const auto other : collisions_.query_box(box, own->mask)) {
        const auto* area = components_.find<MovementAreaComponent>(other);
        const auto* collider = components_.find<ColliderComponent>(other);
        if (other != id && area && area->mode == mode && !collider->solid &&
            (collider->mask & own->layer) != 0) {
            return true;
        }
    }
    return false;
}

bool MovementSystem::grounded(core::EntityId id) const {
    constexpr float probe = 0.0625F; // Logical pixels below the box.
    for (const auto& hit : collisions_.sweep(id, {0.0F, probe})) {
        if (hit.kind != CollisionKind::solid) continue;
        const auto position = components_.find<TransformComponent>(id)->position;
        const auto other = components_.find<TransformComponent>(hit.entity)->position;
        const auto& mine = components_.find<ColliderComponent>(id)->bounds;
        const auto& theirs = components_.find<ColliderComponent>(hit.entity)->bounds;
        // A solid already overlapped does not block, so it does not support.
        if (!core::BoundingBox{mine.minimum + position, mine.maximum + position}.intersects(
                {theirs.minimum + other, theirs.maximum + other})) {
            return true;
        }
    }
    return false;
}

void MovementSystem::settle(core::EntityId id, MovementComponent& movement) const {
    const bool side = perspective_ == MovementPerspective::side_view;
    // Walking is where a mover ends up, even without the capability.
    if (movement.mode != MovementMode::walking && movement.mode != MovementMode::falling &&
        (!has(parameters_for(id, movement).capabilities, movement.mode) ||
         (needs_area(movement.mode) && !in_area(id, movement.mode)))) {
        movement.mode = MovementMode::walking;
        if (side) movement.velocity.y = 0.0F;
    }
    if (side && on_foot(movement.mode) &&
        non_negative(parameters_for(id, movement).gravity) > 0.0F && !grounded(id)) {
        movement.mode = MovementMode::falling;
    }
}

core::Result<void> MovementSystem::request_mode(core::EntityId entity, MovementMode mode) {
    auto* movement = mover(entity);
    if (!movement) return not_found();
    const auto from = movement->mode;
    if (mode == from) return core::Result<void>::success();

    auto next = *movement;
    next.mode = mode;
    const auto parameters = parameters_for(entity, next);
    const bool side = perspective_ == MovementPerspective::side_view;

    if (!has(parameters.capabilities, mode)) {
        return reject("movement.capability_missing", "The mover lacks the capability.");
    }
    if (needs_area(mode) && !in_area(entity, mode)) {
        return reject("movement.no_area", "The mover is not in a suitable area.");
    }
    if (mode == MovementMode::jumping) {
        if (!on_foot(from) && from != MovementMode::climbing) {
            return reject("movement.invalid_transition", "Cannot jump from this mode.");
        }
        if (side && on_foot(from) && !grounded(entity)) {
            return reject("movement.not_grounded", "The mover is not on the ground.");
        }
        const bool configured = side ? non_negative(parameters.jump_speed) > 0.0F &&
                                           non_negative(parameters.gravity) > 0.0F
                                     : movement->jump_duration > std::chrono::nanoseconds::zero();
        if (!configured) {
            return reject("movement.jump_unconfigured", "Jump parameters are not set.");
        }
    }
    if (on_foot(mode)) {
        if (from == MovementMode::jumping) {
            return reject("movement.invalid_transition", "A jump ends by itself.");
        }
        if (side && from == MovementMode::falling && !grounded(entity)) {
            return reject("movement.not_grounded", "The mover is not on the ground.");
        }
    }

    movement->mode = mode;
    if (mode == MovementMode::jumping) {
        if (side) {
            movement->velocity.y = -parameters.jump_speed;
        } else {
            movement->jump_remaining = movement->jump_duration;
        }
    } else if (needs_area(mode) || (side && on_foot(mode))) {
        movement->velocity.y = 0.0F;
    }
    return core::Result<void>::success();
}

core::Result<void> MovementSystem::apply_effect(core::EntityId entity, MovementEffect effect) {
    auto* movement = mover(entity);
    if (!movement) return not_found();
    if (effect.source.empty() || !std::isfinite(effect.speed_scale) || effect.speed_scale < 0.0F ||
        (effect.remaining && *effect.remaining <= std::chrono::nanoseconds::zero())) {
        return reject("movement.invalid_effect", "The movement effect is not valid.");
    }
    std::erase_if(movement->effects,
                  [&](const MovementEffect& old) { return old.source == effect.source; });
    movement->effects.push_back(std::move(effect));
    return core::Result<void>::success();
}

core::Result<void> MovementSystem::remove_effect(core::EntityId entity, std::string_view source) {
    auto* movement = mover(entity);
    if (!movement) return not_found();
    std::erase_if(movement->effects,
                  [&](const MovementEffect& old) { return old.source == source; });
    return core::Result<void>::success();
}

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

        settle(id, *movement);
        const auto parameters = parameters_for(id, *movement);
        const auto mode = movement->mode;
        const bool side = perspective_ == MovementPerspective::side_view;
        // Under gravity x is steered and y is not.
        const bool platform = side && (on_foot(mode) || mode == MovementMode::jumping ||
                                       mode == MovementMode::falling);

        auto& velocity = movement->velocity;
        if (!has(parameters.capabilities, mode) || (!side && mode == MovementMode::falling)) {
            velocity.x = 0.0F;
            if (!platform) velocity.y = 0.0F;
        } else {
            auto command = movement->command.direction;
            if (platform) command.y = 0.0F;
            const auto direction = heading(command, movement->directions);
            auto target = direction * non_negative(parameters.speed);
            if (platform) target.y = velocity.y;
            // Four directions never drift diagonally while turning.
            if (!platform && movement->directions == MovementDirections::four) {
                if (target.x != 0.0F) velocity.y = 0.0F;
                if (target.y != 0.0F) velocity.x = 0.0F;
            }
            const bool stopping = target.x == 0.0F && (platform || target.y == 0.0F);
            const float rate = stopping ? parameters.deceleration : parameters.acceleration;
            velocity = approach(velocity, target, non_negative(rate) * seconds);
        }
        if (platform) {
            if (on_foot(mode)) {
                velocity.y = 0.0F;
            } else {
                velocity.y += non_negative(parameters.gravity) * seconds;
                const float limit = non_negative(parameters.max_fall_speed);
                if (limit > 0.0F) velocity.y = std::min(velocity.y, limit);
            }
        }

        const bool wanted = velocity != core::Vec2f{};
        const auto before = transform->position;
        if (move_axis(id, *transform, velocity.x * seconds, &core::Vec2f::x)) velocity.x = 0.0F;
        const bool falling_before = velocity.y > 0.0F;
        const bool blocked_y =
            move_axis(id, *transform, velocity.y * seconds, &core::Vec2f::y);
        if (blocked_y) velocity.y = 0.0F;

        if (platform && !on_foot(mode)) {
            if (blocked_y && falling_before) {
                movement->mode = MovementMode::walking; // Landed.
            } else if (velocity.y >= 0.0F) {
                movement->mode = MovementMode::falling; // Apex or ceiling.
            }
        } else if (!side && mode == MovementMode::jumping) {
            movement->jump_remaining -= elapsed;
            if (movement->jump_remaining <= std::chrono::nanoseconds::zero()) {
                movement->mode = MovementMode::walking;
            }
        }
        for (auto& effect : movement->effects) {
            if (effect.remaining) *effect.remaining -= elapsed;
        }
        std::erase_if(movement->effects, [](const MovementEffect& effect) {
            return effect.remaining && *effect.remaining <= std::chrono::nanoseconds::zero();
        });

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
