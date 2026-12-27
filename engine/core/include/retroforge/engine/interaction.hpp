#pragma once

#include <retroforge/engine/character.hpp>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// An interaction a character can perform now.
struct InteractionCandidate {
    core::EntityId target{};
    std::string action;
    std::string prompt;
    float distance{};
};

struct InteractionEvent {
    core::EntityId actor{};
    core::AssetId character_id{};
    core::EntityId target{};
    std::string action;
};

// Lets characters interact with any entity that has an InteractionComponent.
//
// The actor is an active entity with a TransformComponent and a
// CharacterReferenceComponent naming the character. A target is another active
// entity with a TransformComponent and an InteractionComponent. Distance and
// direction are measured between collider centres, or the transform position of
// an entity without a collider. A direction counts if it is within 45 degrees.
// facing is where the actor looks, in world space; only must_face uses it.
//
// Both managers must outlive the system. Not thread safe.
class InteractionSystem {
public:
    // Called after the target's receiver. It must not throw.
    using Listener = std::function<void(const InteractionEvent&)>;

    InteractionSystem(const EntityManager& entities, const ComponentManager& components)
        : entities_(entities), components_(components) {}

    void set_listener(Listener listener) { listener_ = std::move(listener); }

    // Why the interaction cannot happen, or success.
    [[nodiscard]] core::Result<void> check(const Character& character, core::EntityId actor,
                                           core::EntityId target, std::string_view action,
                                           core::Vec2f facing) const;

    // Every interaction that passes check, nearest first, then by entity ID and
    // declaration order.
    [[nodiscard]] std::vector<InteractionCandidate> candidates(const Character& character,
                                                               core::EntityId actor,
                                                               core::Vec2f facing) const;

    // Checks, then calls the handler of the target's EventReceiverComponent, if
    // any, with the actor and action, then the listener. It changes nothing
    // itself. The handler follows the rules of EventReceiverComponent.
    [[nodiscard]] core::Result<InteractionEvent> interact(const Character& character,
                                                          core::EntityId actor,
                                                          core::EntityId target,
                                                          std::string_view action,
                                                          core::Vec2f facing);

private:
    const EntityManager& entities_;
    const ComponentManager& components_;
    Listener listener_;
};

} // namespace retroforge::engine
