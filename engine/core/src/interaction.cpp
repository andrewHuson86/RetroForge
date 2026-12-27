#include <retroforge/engine/interaction.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;

Done reject(const char* code, const char* message) {
    return Done::failure({core::ErrorCategory::invalid_argument, code, message});
}

// The point of an active entity, or nothing if it has no usable one.
std::optional<core::Vec2f> centre(const EntityManager& entities,
                                  const ComponentManager& components, core::EntityId id) {
    const Entity* entity = entities.find(id);
    if (!entity || !entity->active || entity->destroy_requested) return std::nullopt;
    const auto* transform = components.find<TransformComponent>(id);
    if (!transform) return std::nullopt;
    core::Vec2f point = transform->position;
    if (const auto* collider = components.find<ColliderComponent>(id)) {
        point = point + (collider->bounds.minimum + collider->bounds.maximum) * 0.5F;
    }
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) return std::nullopt;
    return point;
}

// Whether to is within 45 degrees of direction. A zero to counts; a zero or
// non-finite direction does not.
bool towards(core::Vec2f direction, core::Vec2f to) {
    const double x = direction.x;
    const double y = direction.y;
    if (!std::isfinite(x) || !std::isfinite(y) || (x == 0.0 && y == 0.0)) return false;
    const double dot = x * to.x + y * to.y;
    const double lengths = (x * x + y * y) * (double{to.x} * to.x + double{to.y} * to.y);
    return dot >= 0.0 && 2.0 * dot * dot >= lengths;
}

const Interaction* offered(const InteractionComponent& component, std::string_view action) {
    if (component.action == action) return &component;
    const auto found = std::find_if(component.additional.begin(), component.additional.end(),
                                    [&](const Interaction& each) { return each.action == action; });
    return found == component.additional.end() ? nullptr : &*found;
}

} // namespace

core::Result<void> InteractionSystem::check(const Character& character, core::EntityId actor,
                                            core::EntityId target, std::string_view action,
                                            core::Vec2f facing) const {
    const auto from = centre(entities_, components_, actor);
    const auto* reference = components_.find<CharacterReferenceComponent>(actor);
    if (!from || !reference || reference->character_id != character.instance_id()) {
        return reject("interaction.invalid_actor", "The entity does not stand for the character.");
    }
    if (!character.available()) {
        return reject("interaction.character_unavailable", "The character is unavailable.");
    }
    const auto to = centre(entities_, components_, target);
    const auto* component = components_.find<InteractionComponent>(target);
    if (actor == target || !to || !component) {
        return reject("interaction.invalid_target", "The entity cannot be interacted with.");
    }
    const Interaction* interaction = action.empty() ? nullptr : offered(*component, action);
    if (!interaction) {
        return reject("interaction.not_offered", "The target does not offer this interaction.");
    }
    if (!interaction->enabled) {
        return reject("interaction.disabled", "The interaction is not available now.");
    }
    if (!character.can_interact(action)) {
        return reject("interaction.not_allowed", "The character cannot do this.");
    }
    const core::Vec2f offset = *to - *from;
    const float range = interaction->range;
    if (!std::isfinite(range) || range < 0.0F || std::hypot(offset.x, offset.y) > range) {
        return reject("interaction.out_of_range", "The target is out of range.");
    }
    const core::Vec2f side = interaction->side;
    if ((interaction->must_face && !towards(facing, offset)) ||
        (side != core::Vec2f{} && !towards(side, *from - *to))) {
        return reject("interaction.wrong_direction", "Wrong direction for this interaction.");
    }
    for (const auto& id : interaction->required_items) {
        if (character.inventory().count(id) == 0) {
            return reject("interaction.requirement_not_met", "A required item is missing.");
        }
    }
    if (!interaction->required_statistics.empty()) {
        const auto totals = character.statistics();
        if (!totals) return Done::failure(totals.error());
        for (const auto& [name, minimum] : interaction->required_statistics) {
            const auto found = totals.value().find(name);
            if ((found == totals.value().end() ? 0 : found->second) < minimum) {
                return reject("interaction.requirement_not_met", "A statistic is too low.");
            }
        }
    }
    return Done::success();
}

std::vector<InteractionCandidate> InteractionSystem::candidates(const Character& character,
                                                                core::EntityId actor,
                                                                core::Vec2f facing) const {
    std::vector<InteractionCandidate> result;
    const auto from = centre(entities_, components_, actor);
    if (!from) return result;
    for (const auto target : entities_.ids()) {
        const auto* component = components_.find<InteractionComponent>(target);
        if (!component) continue;
        const auto add = [&](const Interaction& each) {
            // A repeated action is listed once.
            if (offered(*component, each.action) != &each ||
                !check(character, actor, target, each.action, facing)) {
                return;
            }
            const auto offset = *centre(entities_, components_, target) - *from;
            result.push_back(
                {target, each.action, each.prompt, std::hypot(offset.x, offset.y)});
        };
        add(*component);
        for (const auto& each : component->additional) add(each);
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const InteractionCandidate& a, const InteractionCandidate& b) {
                         return a.distance < b.distance;
                     });
    return result;
}

core::Result<InteractionEvent> InteractionSystem::interact(const Character& character,
                                                           core::EntityId actor,
                                                           core::EntityId target,
                                                           std::string_view action,
                                                           core::Vec2f facing) {
    using Happened = core::Result<InteractionEvent>;
    const auto allowed = check(character, actor, target, action, facing);
    if (!allowed) return Happened::failure(allowed.error());
    // Owns its text, so a handler may change the component.
    InteractionEvent event{actor, character.instance_id(), target, std::string(action)};
    const auto* receiver = components_.find<EventReceiverComponent>(target);
    // Copies, so a callback may replace itself.
    if (receiver && receiver->handler) {
        const auto handler = receiver->handler;
        handler(event.actor, event.action);
    }
    if (const Listener listener = listener_) listener(event);
    return Happened::success(std::move(event));
}

} // namespace retroforge::engine
