#include <retroforge/engine/trigger_system.hpp>

#include "event_internal.hpp"

#include <retroforge/core/asset_registry.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace retroforge::engine {
namespace {

using core::AssetId;
using core::EventValue;
using core::TriggerCategory;
using detail::event_error;
using detail::event_reject;
using Done = core::Result<void>;
using Json = nlohmann::json;

constexpr const char* status_names[] = {"available", "active", "completed", "failed", "abandoned"};

struct Facts {
    TriggerCategory category{};
    AssetId actor{};
    EventPayload payload; // Includes "actor_id" if the category carries it.
    // The quest or step whose runtime triggers end with this notification.
    AssetId ended{};
    std::string ended_step;
};

std::int64_t whole(std::uint64_t value) {
    return static_cast<std::int64_t>(
        std::min(value, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())));
}

Facts reputation_facts(TriggerCategory category, const ReputationChange& change) {
    return {category,
            change.actor_id,
            {{"target_id", change.target_id},
             {"before", change.before},
             {"after", change.after},
             {"before_level", change.before_level},
             {"after_level", change.after_level}},
            {},
            {}};
}

Facts quest_facts(TriggerCategory category, const QuestRef& quest) {
    Facts facts{category, quest.owner_id, {{"instance_id", quest.instance_id}}, {}, {}};
    if (!quest.definition_id.is_null()) facts.payload["definition_id"] = quest.definition_id;
    facts.payload["before"] =
        std::string(status_names[static_cast<std::size_t>(quest.before)]);
    facts.payload["after"] = std::string(status_names[static_cast<std::size_t>(quest.after)]);
    return facts;
}

Facts progression_facts(TriggerCategory category, const ProgressionRef& progression) {
    return {category,
            progression.character_id,
            {{"definition_id", progression.definition_id}},
            {},
            {}};
}

Facts effect_facts(TriggerCategory category, const EffectRef& effect) {
    Facts facts{category, effect.target_id, {{"effect_id", effect.effect_id}}, {}, {}};
    if (!effect.source_id.is_null()) facts.payload["source_id"] = effect.source_id;
    return facts;
}

Facts effect_facts(TriggerCategory category, const EffectRef& effect, std::uint32_t stacks) {
    auto facts = effect_facts(category, effect);
    facts.payload["stacks"] = static_cast<std::int64_t>(stacks);
    return facts;
}

struct Describe {
    Facts operator()(const EffectApplied& n) const {
        return effect_facts(TriggerCategory::effect_applied, n.effect, n.stacks);
    }
    Facts operator()(const EffectChanged& n) const {
        auto facts = effect_facts(TriggerCategory::effect_changed, n.effect);
        facts.payload["before"] = static_cast<std::int64_t>(n.before);
        facts.payload["after"] = static_cast<std::int64_t>(n.after);
        return facts;
    }
    Facts operator()(const EffectTicked& n) const {
        return effect_facts(TriggerCategory::effect_ticked, n.effect, n.stacks);
    }
    Facts operator()(const EffectExpired& n) const {
        return effect_facts(TriggerCategory::effect_expired, n.effect, n.stacks);
    }
    Facts operator()(const EffectRemoved& n) const {
        auto facts = effect_facts(TriggerCategory::effect_removed, n.effect, n.stacks);
        facts.payload["reason"] = std::string(n.reason == EffectEnd::dispelled  ? "dispelled"
                                              : n.reason == EffectEnd::replaced ? "replaced"
                                                                                : "removed");
        return facts;
    }
    Facts operator()(const ItemCrafted& n) const {
        return {TriggerCategory::item_crafted, n.crafter_id, {{"recipe_id", n.recipe_id}}, {}, {}};
    }
    Facts operator()(const CraftingFailed& n) const {
        return {TriggerCategory::crafting_failed,
                n.crafter_id,
                {{"recipe_id", n.recipe_id}, {"reason", n.reason}},
                {},
                {}};
    }
    Facts operator()(const ExperienceGained& n) const {
        auto facts = progression_facts(TriggerCategory::experience_gained, n.progression);
        facts.payload["before"] = n.before;
        facts.payload["after"] = n.after;
        facts.payload["source"] = n.source;
        return facts;
    }
    Facts operator()(const LevelChanged& n) const {
        auto facts = progression_facts(TriggerCategory::level_changed, n.progression);
        facts.payload["before"] = static_cast<std::int64_t>(n.before);
        facts.payload["after"] = static_cast<std::int64_t>(n.after);
        return facts;
    }
    Facts operator()(const ProgressionRewardGranted& n) const {
        auto facts =
            progression_facts(TriggerCategory::progression_reward_granted, n.progression);
        facts.payload["reward_id"] = n.reward.id;
        facts.payload["type"] = n.reward.type;
        facts.payload["key"] = n.reward.key;
        facts.payload["level"] = static_cast<std::int64_t>(n.reward.level);
        facts.payload["amount"] = n.reward.amount;
        facts.payload["before"] = n.change.before;
        facts.payload["after"] = n.change.after;
        if (!n.reward.target.is_null()) facts.payload["target_id"] = n.reward.target;
        return facts;
    }
    Facts operator()(const SkillNodeLearned& n) const {
        return {TriggerCategory::skill_node_learned,
                n.character_id,
                {{"tree_id", n.tree_id},
                 {"node_id", n.node_id},
                 {"rank", static_cast<std::int64_t>(n.rank)}},
                {},
                {}};
    }
    Facts operator()(const AbilityLearned& n) const {
        return {TriggerCategory::ability_learned,
                n.character_id,
                {{"ability_id", n.ability_id}},
                {},
                {}};
    }
    Facts operator()(const ReputationValueChanged& n) const {
        return reputation_facts(TriggerCategory::reputation_value_changed, n.change);
    }
    Facts operator()(const ReputationLevelChanged& n) const {
        return reputation_facts(TriggerCategory::reputation_level_changed, n.change);
    }
    Facts operator()(const ReputationThresholdCrossed& n) const {
        auto facts =
            reputation_facts(TriggerCategory::reputation_threshold_crossed, n.change);
        facts.payload["threshold"] = n.threshold;
        facts.payload["level"] = n.level;
        facts.payload["rising"] = n.rising;
        return facts;
    }
    Facts operator()(const QuestAvailable& n) const {
        return quest_facts(TriggerCategory::quest_available, n.quest);
    }
    Facts operator()(const QuestActivated& n) const {
        return quest_facts(TriggerCategory::quest_activated, n.quest);
    }
    Facts operator()(const QuestProgressed& n) const {
        auto facts = quest_facts(TriggerCategory::quest_progressed, n.quest);
        facts.payload["before"] = whole(n.before);
        facts.payload["after"] = whole(n.after);
        facts.payload["step_id"] = n.step_id;
        facts.payload["objective_id"] = n.objective_id;
        return facts;
    }
    Facts operator()(const QuestObjectiveCompleted& n) const {
        auto facts = quest_facts(TriggerCategory::quest_objective_completed, n.quest);
        facts.payload["step_id"] = n.step_id;
        facts.payload["objective_id"] = n.objective_id;
        return facts;
    }
    Facts operator()(const QuestStepCompleted& n) const {
        auto facts = quest_facts(TriggerCategory::quest_step_completed, n.quest);
        facts.payload["step_id"] = n.step_id;
        facts.ended = n.quest.instance_id;
        facts.ended_step = n.step_id;
        return facts;
    }
    Facts ending(TriggerCategory category, const QuestRef& quest) const {
        auto facts = quest_facts(category, quest);
        facts.ended = quest.instance_id;
        return facts;
    }
    Facts operator()(const QuestCompleted& n) const {
        return ending(TriggerCategory::quest_completed, n.quest);
    }
    Facts operator()(const QuestFailed& n) const {
        return ending(TriggerCategory::quest_failed, n.quest);
    }
    Facts operator()(const QuestAbandoned& n) const {
        return ending(TriggerCategory::quest_abandoned, n.quest);
    }
    Facts operator()(const GameplayNotification& n) const {
        return {n.category, n.actor_id, n.fields, {}, {}};
    }
};

// Whether a game's notification only has fields its category carries.
bool well_formed(const GameplayNotification& notification) {
    const auto category = notification.category;
    // The categories from here have their own notification types, except the
    // last, which SequencePlayer sends this way.
    if (category >= TriggerCategory::reputation_value_changed &&
        category != TriggerCategory::sequence_completed) {
        return false;
    }
    return std::all_of(
        notification.fields.begin(), notification.fields.end(), [&](const auto& field) {
            const auto type = core::payload_field(category, field.first);
            return field.first != "actor_id" && type &&
                   field.second.index() == static_cast<std::size_t>(*type);
        });
}

bool matches(const core::TriggerData& data, const Facts& facts) {
    const auto equals = [&](const std::string& name, const EventValue& value) {
        const auto found = facts.payload.find(name);
        return found != facts.payload.end() && found->second == value;
    };
    return data.category == facts.category &&
           (!data.actor || equals("actor_id", *data.actor)) &&
           (!data.source || equals("source_id", *data.source)) &&
           std::all_of(data.match.begin(), data.match.end(), [&](const auto& filter) {
               return equals(filter.first, filter.second.value);
           });
}

} // namespace

TriggerSystem::TriggerSystem(const core::AssetRegistry& registry, EventInterpreter& events)
    : registry_(registry), events_(events) {
    events_.set_router(
        [this](const DomainNotification& notification) { return route(notification); });
}

core::Result<AssetId> TriggerSystem::add(core::TriggerData data, core::RuntimeOwner owner) {
    const auto id = AssetId::generate();
    if (!id) return id;
    const auto added =
        events_.add_runtime_trigger({id.value(), std::move(owner), std::move(data)});
    return added ? id : core::Result<AssetId>::failure(added.error());
}

bool TriggerSystem::remove(const AssetId& id) {
    if (!events_.remove_runtime_trigger(id)) return false;
    spent_.erase(id);
    return true;
}

void TriggerSystem::remove_owned(const AssetId& owner, std::string_view step) {
    std::vector<AssetId> ids;
    for (const auto& trigger : events_.runtime_definitions().triggers) {
        if (trigger.owner.id == owner && (step.empty() || trigger.owner.step == step)) {
            ids.push_back(trigger.id);
        }
    }
    for (const auto& id : ids) remove(id);
}

std::vector<EventRequest> TriggerSystem::route(const DomainNotification& notification) {
    std::vector<EventRequest> requests;
    const auto report = [this](const AssetId& id, const core::Error& error) {
        if (errors_) errors_(id, error);
    };
    if (const auto* game = std::get_if<GameplayNotification>(&notification);
        game && !well_formed(*game)) {
        report({}, event_error("trigger.notification", "The notification is malformed."));
        return requests;
    }
    Facts facts = std::visit(Describe{}, notification);
    if (core::payload_field(facts.category, "actor_id") && !facts.actor.is_null()) {
        facts.payload["actor_id"] = facts.actor;
    }

    const auto consider = [&](const AssetId& id, const core::TriggerData& data, bool enabled) {
        if (!enabled || spent_.contains(id) || !matches(data, facts)) return;
        if (data.condition) {
            const auto met = events_.check(*data.condition, facts.actor, facts.payload);
            if (!met) report(id, met.error());
            if (!met || !met.value()) return;
        }
        EventRequest request{data.event, facts.actor, facts.payload};
        if (data.policy == core::TriggerPolicy::once) {
            spent_.insert(id);
            request.rejected = [this, id] { spent_.erase(id); };
        }
        requests.push_back(std::move(request));
    };

    std::vector<std::shared_ptr<const core::TriggerDefinition>> assets;
    for (const auto& asset : registry_.enumerate()) {
        if (auto trigger = std::dynamic_pointer_cast<const core::TriggerDefinition>(asset)) {
            assets.push_back(std::move(trigger));
        }
    }
    std::sort(assets.begin(), assets.end(), [](const auto& a, const auto& b) {
        return a->metadata().id < b->metadata().id;
    });
    for (const auto& asset : assets) {
        const AssetId id = asset->metadata().id;
        auto valid = asset->validate();
        if (valid) {
            valid = core::check_trigger_references(asset->data(), registry_,
                                                   events_.runtime_definitions());
        }
        if (!valid) {
            report(id, valid.error());
            continue;
        }
        consider(id, asset->data(),
                 events_.trigger_override(id).value_or(asset->data().enabled));
    }
    for (const auto& trigger : events_.runtime_definitions().triggers) {
        consider(trigger.id, trigger.data, trigger.data.enabled);
    }
    if (!facts.ended.is_null()) remove_owned(facts.ended, facts.ended_step);
    return requests;
}

bool TriggerSystem::saved(const AssetId& id) const {
    for (const auto& trigger : events_.runtime_definitions().triggers) {
        if (trigger.id == id) return trigger.data.persistence == core::TriggerPersistence::saved;
    }
    const auto found = registry_.find(id);
    if (!found) return false;
    const auto* asset = dynamic_cast<const core::TriggerDefinition*>(found.value().get());
    return asset && asset->data().persistence == core::TriggerPersistence::saved;
}

core::Result<std::string> TriggerSystem::serialize() const {
    using Saved = core::Result<std::string>;
    core::RuntimeDefinitions kept = events_.runtime_definitions();
    std::erase_if(kept.events, [](const auto& event) { return !event.persistent; });
    std::erase_if(kept.triggers, [](const auto& trigger) {
        return trigger.data.persistence != core::TriggerPersistence::saved;
    });
    // A persistent event may still name a session one, which could not load.
    if (const auto valid =
            core::validate_runtime_definitions(kept, events_.schemas(), registry_);
        !valid) {
        return Saved::failure(valid.error());
    }
    const auto definitions = core::serialize_runtime_definitions(kept);
    if (!definitions) return definitions;

    Json spent = Json::array();
    for (const auto& id : spent_) {
        if (saved(id)) spent.push_back(id.to_string());
    }
    Json overrides = Json::object();
    for (const auto& [id, enabled] : events_.trigger_overrides()) {
        if (saved(id)) overrides[id.to_string()] = enabled;
    }
    return Saved::success(Json{{"format_version", 1},
                               {"spent", std::move(spent)},
                               {"enabled", std::move(overrides)},
                               {"definitions", Json::parse(definitions.value())}}
                              .dump());
}

core::Result<TriggerSystem::State> TriggerSystem::parse(std::string_view serialized) const {
    const auto bad = [] {
        return core::Result<State>::failure(
            event_reject("trigger.save", "The trigger state is malformed.").error());
    };
    const Json document = Json::parse(serialized, nullptr, false);
    if (!document.is_object() || document.size() != 4 || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("spent") ||
        !document["spent"].is_array() || !document.contains("enabled") ||
        !document["enabled"].is_object() || !document.contains("definitions")) {
        return bad();
    }
    std::set<AssetId> spent;
    for (const auto& entry : document["spent"]) {
        if (!entry.is_string()) return bad();
        const auto id = AssetId::parse(entry.get<std::string>());
        if (!id) return bad();
        spent.insert(id.value());
    }
    std::map<AssetId, bool> enabled;
    for (const auto& [name, value] : document["enabled"].items()) {
        const auto id = AssetId::parse(name);
        if (!id || !value.is_boolean()) return bad();
        enabled[id.value()] = value.get<bool>();
    }
    auto definitions = core::parse_runtime_definitions(document["definitions"].dump());
    if (!definitions) return core::Result<State>::failure(definitions.error());
    if (const auto valid = core::validate_runtime_definitions(definitions.value(),
                                                              events_.schemas(), registry_);
        !valid) {
        return core::Result<State>::failure(valid.error());
    }
    return core::Result<State>::success(
        {std::move(spent), std::move(enabled), std::move(definitions.value())});
}

core::Result<void> TriggerSystem::check(std::string_view serialized) const {
    const auto state = parse(serialized);
    return state ? Done::success() : Done::failure(state.error());
}

Done TriggerSystem::load(std::string_view serialized) {
    auto state = parse(serialized);
    if (!state) return Done::failure(state.error());
    if (const auto loaded =
            events_.load_runtime_definitions(std::move(state.value().definitions));
        !loaded) {
        return loaded;
    }
    // State of triggers the project no longer has is dropped.
    for (const auto& [id, value] : state.value().enabled) {
        static_cast<void>(events_.set_trigger_enabled(id, value));
    }
    spent_ = std::move(state.value().spent);
    return Done::success();
}

core::Result<GameplayNotification> interact_with_tile(const core::TileDefinition& tile,
                                                      const Character& character,
                                                      core::Vec2f from,
                                                      core::Vec2f tile_centre) {
    using Happened = core::Result<GameplayNotification>;
    const auto refuse = [](const char* code, const char* message) {
        return Happened::failure(event_error(code, message));
    };
    const auto& interaction = tile.data().interaction;
    if (!interaction) {
        return refuse("interaction.not_offered", "The tile offers no interaction.");
    }
    if (!character.available()) {
        return refuse("interaction.character_unavailable", "The character is unavailable.");
    }
    if (!character.can_interact(interaction->action)) {
        return refuse("interaction.not_allowed", "The character cannot do this.");
    }
    const float distance = std::hypot(tile_centre.x - from.x, tile_centre.y - from.y);
    if (!(distance <= interaction->range)) {
        return refuse("interaction.out_of_range", "The tile is out of range.");
    }
    return Happened::success({TriggerCategory::object_interacted,
                              character.instance_id(),
                              {{"key", interaction->action},
                               {"source_id", tile.metadata().id}}});
}

} // namespace retroforge::engine
