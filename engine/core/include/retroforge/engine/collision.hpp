#pragma once

#include <retroforge/core/math.hpp>
#include <retroforge/engine/components.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace retroforge::engine {

// A trigger pair is one where either collider is a trigger.
enum class CollisionKind { solid, trigger };
enum class CollisionPhase { began, stayed, ended };

struct CollisionEvent {
    CollisionPhase phase{};
    CollisionKind kind{};
    core::EntityId first{};  // The lower ID.
    core::EntityId second{};

    friend bool operator==(const CollisionEvent&, const CollisionEvent&) = default;
};

struct SweepHit {
    core::EntityId entity{};
    CollisionKind kind{}; // As for CollisionEvent.
    float time{};         // Fraction of the displacement, in [0, 1).
};

// Axis-aligned collision between active entities that have a TransformComponent
// and a ColliderComponent. It only reads them: it never moves anything.
//
// Boxes that only touch do not overlap. A box with no area, or with a
// non-finite edge, never collides. Both managers must outlive the system.
// Every query compares all colliders. Not thread safe.
class CollisionSystem {
public:
    CollisionSystem(const EntityManager& entities, const ComponentManager& components)
        : entities_(entities), components_(components) {}

    // Compares the current pairs with those of the previous call. Events are
    // ordered by (first, second). A pair whose kind changed gives ended (old
    // kind) then began (new kind). Pairs of removed, inactive or dying entities
    // end, so an ID in an ended event may no longer exist.
    [[nodiscard]] std::vector<CollisionEvent> update();

    // Queries use current positions, return creation order and include
    // colliders, solid or trigger, whose layer shares a bit with mask.
    [[nodiscard]] std::vector<core::EntityId> query_box(
        const core::BoundingBox& area, std::uint32_t mask = all_collision_layers) const;
    // A point on an edge is outside.
    [[nodiscard]] std::vector<core::EntityId> query_point(
        core::Vec2f point, std::uint32_t mask = all_collision_layers) const;

    // Colliders that entity's box would overlap while moving by displacement in
    // a straight line, earliest first, then by ID. Layers and masks of both
    // apply. Catches boxes passed entirely through. Empty if the entity has no
    // usable collider or the displacement is not finite.
    [[nodiscard]] std::vector<SweepHit> sweep(core::EntityId entity,
                                              core::Vec2f displacement) const;

private:
    struct Body {
        core::EntityId id;
        core::BoundingBox box; // In world space.
        const ColliderComponent* collider{};
    };
    using Pairs = std::map<std::pair<std::uint64_t, std::uint64_t>, CollisionKind>;

    [[nodiscard]] std::optional<Body> body(core::EntityId id) const noexcept;
    [[nodiscard]] std::vector<Body> bodies() const;

    const EntityManager& entities_;
    const ComponentManager& components_;
    Pairs previous_;
};

} // namespace retroforge::engine
