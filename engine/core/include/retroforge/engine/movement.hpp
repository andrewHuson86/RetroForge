#pragma once

#include <retroforge/engine/collision.hpp>

#include <chrono>
#include <memory>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// The values used for one mover in one step.
struct MovementParameters {
    float speed{};
    float acceleration{};
    float deceleration{};
    std::uint32_t capabilities{};
    float jump_speed{};
    float gravity{};
    float max_fall_speed{};
};

// What jumping and falling mean. In side_view, +y is down and gravity applies.
// In top_down there is no height: a jump is a timed state, and falling holds the
// mover still until another mode is requested.
enum class MovementPerspective { top_down, side_view };

// Extension point for computed changes to one step's parameters. speed is that of
// movement.mode. Effects apply after modifiers. modify must not add or remove
// entities or components.
class MovementModifier {
public:
    virtual ~MovementModifier() = default;
    virtual void modify(core::EntityId entity, const MovementComponent& movement,
                        MovementParameters& parameters) const = 0;
};

// Moves active entities that have a TransformComponent and a MovementComponent,
// one at a time in creation order, so a later mover sees the earlier ones at
// their new positions. Call step once per fixed simulation step, outside
// ComponentManager::update.
//
// Solid colliders block; triggers never do. Each step moves along x, then along
// y, so a blocked axis leaves the other free to slide. A mover stops exactly in
// contact. A solid it already overlaps does not block it, so it can get out.
// An entity without a usable collider moves freely.
//
// The entities, components and collision system must outlive this. Not thread
// safe.
class MovementSystem {
public:
    MovementSystem(const EntityManager& entities, ComponentManager& components,
                   const CollisionSystem& collisions,
                   MovementPerspective perspective = MovementPerspective::top_down)
        : entities_(entities), components_(components), collisions_(collisions),
          perspective_(perspective) {}

    [[nodiscard]] MovementPerspective perspective() const noexcept { return perspective_; }

    // Modifiers apply in the order added. Null is ignored.
    void add_modifier(std::shared_ptr<const MovementModifier> modifier);

    // Does nothing unless elapsed is positive.
    void step(std::chrono::nanoseconds elapsed);

    // The interface for input, AI, events and equipment. Requesting the current
    // mode succeeds and changes nothing. On failure nothing changes. Errors:
    // movement.not_found, movement.capability_missing, movement.no_area,
    // movement.invalid_transition, movement.not_grounded and
    // movement.jump_unconfigured. Not for use inside a modifier.
    [[nodiscard]] core::Result<void> request_mode(core::EntityId entity, MovementMode mode);

    // Adds effect, replacing one with the same source. Fails with
    // movement.invalid_effect for an empty source, a negative or non-finite
    // scale, or a duration that is not positive.
    [[nodiscard]] core::Result<void> apply_effect(core::EntityId entity, MovementEffect effect);
    // Succeeds if there is no effect from source.
    [[nodiscard]] core::Result<void> remove_effect(core::EntityId entity,
                                                   std::string_view source);

private:
    [[nodiscard]] MovementComponent* mover(core::EntityId id) noexcept;
    [[nodiscard]] MovementParameters parameters_for(core::EntityId id,
                                                    const MovementComponent& movement) const;
    [[nodiscard]] bool in_area(core::EntityId id, MovementMode mode) const;
    [[nodiscard]] bool grounded(core::EntityId id) const;
    // Leaves a mode whose area, capability or support is gone.
    void settle(core::EntityId id, MovementComponent& movement) const;

    // Moves one axis and reports whether a solid cut the movement short.
    bool move_axis(core::EntityId id, TransformComponent& transform, float delta,
                   float core::Vec2f::*axis) const;

    const EntityManager& entities_;
    ComponentManager& components_;
    const CollisionSystem& collisions_;
    MovementPerspective perspective_;
    std::vector<std::shared_ptr<const MovementModifier>> modifiers_;
};

} // namespace retroforge::engine
