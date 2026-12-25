#pragma once

#include <retroforge/engine/collision.hpp>

#include <chrono>
#include <memory>
#include <vector>

namespace retroforge::engine {

// The values used for one mover in one step.
struct MovementParameters {
    float speed{};
    float acceleration{};
    float deceleration{};
    std::uint32_t capabilities{};
};

// Extension point for speed changes, restrictions and, later, movement modes
// such as jumping, swimming and climbing. modify must not add or remove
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
                   const CollisionSystem& collisions)
        : entities_(entities), components_(components), collisions_(collisions) {}

    // Modifiers apply in the order added. Null is ignored.
    void add_modifier(std::shared_ptr<const MovementModifier> modifier);

    // Does nothing unless elapsed is positive.
    void step(std::chrono::nanoseconds elapsed);

private:
    // Moves one axis and reports whether a solid cut the movement short.
    bool move_axis(core::EntityId id, TransformComponent& transform, float delta,
                   float core::Vec2f::*axis) const;

    const EntityManager& entities_;
    ComponentManager& components_;
    const CollisionSystem& collisions_;
    std::vector<std::shared_ptr<const MovementModifier>> modifiers_;
};

} // namespace retroforge::engine
