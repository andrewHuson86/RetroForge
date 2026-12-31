#include <retroforge/core/event_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/reputation_definition.hpp>

#include <cmath>
#include <set>

namespace retroforge::core {
namespace {

using Outcome = Result<void>;

Outcome reject(const char* code, const char* message) {
    return Outcome::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool scalar(ValueType type) { return type <= ValueType::id; }

bool holds_type(const EventValue& value, ValueType type) {
    switch (type) {
    case ValueType::boolean: return std::holds_alternative<bool>(value);
    case ValueType::integer: return std::holds_alternative<std::int64_t>(value);
    case ValueType::number:
        return std::holds_alternative<double>(value) && std::isfinite(std::get<double>(value));
    case ValueType::text: return std::holds_alternative<std::string>(value);
    case ValueType::id:
        return std::holds_alternative<AssetId>(value) && !std::get<AssetId>(value).is_null();
    default: return std::holds_alternative<Document>(value);
    }
}

// Where an operand appears.
struct Scope {
    const std::map<std::string, EventVariable>* variables{}; // Null in a trigger.
    std::optional<TriggerCategory> category;                // Set in a trigger.
};

Outcome valid_operand(const Operand& operand, const Scope& scope) {
    const auto bad = [] { return reject("invalid_value", "A value or its type is invalid."); };
    if (operand.type > ValueType::trigger || operand.source > ValueSource::payload) return bad();
    if (operand.source == ValueSource::literal) {
        return holds_type(operand.value, operand.type) ? Outcome::success() : bad();
    }
    if (blank(operand.name) || !scalar(operand.type)) return bad();
    if (operand.source == ValueSource::variable) {
        if (scope.variables == nullptr) return bad();
        const auto found = scope.variables->find(operand.name);
        if (found == scope.variables->end() || found->second.initial.type != operand.type) {
            return reject("invalid_variable", "A variable is undeclared or has another type.");
        }
    }
    if (operand.source == ValueSource::payload && scope.category &&
        payload_field(*scope.category, operand.name) != operand.type) {
        return reject("invalid_payload_field", "The notification has no such field.");
    }
    return Outcome::success();
}

Outcome valid_typed(const std::optional<Operand>& operand, ValueType type, const Scope& scope) {
    if (!operand || operand->type != type) {
        return reject("invalid_condition", "A condition operand is missing or has a wrong type.");
    }
    return valid_operand(*operand, scope);
}

Outcome valid_condition(const Condition& condition, const Scope& scope, std::size_t depth,
                        std::size_t& nodes) {
    const auto bad = [] { return reject("invalid_condition", "A condition is malformed."); };
    if (depth > max_condition_depth || ++nodes > max_condition_nodes ||
        condition.type > ConditionType::world || condition.status > QuestStatus::abandoned ||
        condition.progress > ProgressState::completed ||
        condition.comparison > Comparison::greater_equal ||
        (condition.minimum && condition.maximum && *condition.minimum > *condition.maximum)) {
        return bad();
    }
    const bool group = condition.type <= ConditionType::none_of;
    if (group) {
        if (condition.children.empty() ||
            (condition.type == ConditionType::none_of && condition.children.size() != 1) ||
            condition.subject || condition.target) {
            return bad();
        }
        for (const auto& child : condition.children) {
            if (auto valid = valid_condition(child, scope, depth + 1, nodes); !valid) return valid;
        }
        return Outcome::success();
    }
    if (!condition.children.empty()) return bad();
    if (condition.subject) {
        if (auto valid = valid_typed(condition.subject, ValueType::id, scope); !valid) return valid;
    }
    const bool ranged = condition.minimum || condition.maximum;
    switch (condition.type) {
    case ConditionType::reputation:
        if (!ranged && !condition.level) return bad();
        return valid_typed(condition.target, ValueType::id, scope);
    case ConditionType::quest_state:
        return valid_typed(condition.target, ValueType::id, scope);
    case ConditionType::step_state:
    case ConditionType::objective_state:
        if (blank(condition.key)) return bad();
        return valid_typed(condition.target, ValueType::id, scope);
    case ConditionType::inventory:
        if (!ranged || condition.minimum.value_or(0) < 0 || condition.maximum.value_or(0) < 0) {
            return bad();
        }
        return valid_typed(condition.target, ValueType::id, scope);
    case ConditionType::statistic:
        return !blank(condition.key) && ranged ? Outcome::success() : bad();
    case ConditionType::world: return blank(condition.key) ? bad() : Outcome::success();
    case ConditionType::compare: {
        if (!condition.left || !condition.right || condition.left->type != condition.right->type ||
            !scalar(condition.left->type)) {
            return bad();
        }
        const bool ordering = condition.comparison >= Comparison::less;
        if (ordering && condition.left->type != ValueType::integer &&
            condition.left->type != ValueType::number) {
            return bad();
        }
        if (auto valid = valid_operand(*condition.left, scope); !valid) return valid;
        return valid_operand(*condition.right, scope);
    }
    default: return bad();
    }
}

Outcome valid_event(const EventData& data, const ActionSchemas& schemas, std::size_t nesting);

// Checks a nested definition held by a literal.
Outcome valid_document(const Operand& operand, const ActionSchemas& schemas, std::size_t nesting) {
    const auto bad = [] {
        return reject("invalid_nested_definition", "A nested definition is invalid.");
    };
    if (nesting >= max_definition_nesting) return bad();
    const std::string& json = std::get<Document>(operand.value).json;
    if (operand.type == ValueType::event) {
        const auto event = parse_event_data(json);
        return event ? valid_event(event.value(), schemas, nesting + 1) : bad();
    }
    if (operand.type == ValueType::trigger) {
        const auto trigger = parse_trigger_data(json);
        return trigger && validate_trigger_data(trigger.value()) ? Outcome::success() : bad();
    }
    // A step or objective is checked as part of the smallest quest holding it.
    std::string quest = json;
    if (operand.type == ValueType::quest_step) quest = "{\"steps\":[" + json + "]}";
    if (operand.type == ValueType::quest_objective) {
        quest = "{\"steps\":[{\"id\":\"step\",\"objectives\":[" + json + "]}]}";
    }
    auto parsed = parse_quest_data(quest);
    if (!parsed) return bad();
    // A lone step may branch to steps of the quest it will join.
    if (operand.type == ValueType::quest_step) {
        for (auto& step : parsed.value().steps) step.branches.clear();
    }
    return validate_quest_data(parsed.value()) ? Outcome::success() : bad();
}

Outcome valid_action(const EventAction& action, const ActionSchemas& schemas, const Scope& scope,
                     std::size_t nesting, std::size_t& nodes) {
    const auto schema = schemas.find(action.type);
    if (schema == schemas.end()) return reject("unknown_action", "The action ID is unknown.");
    const auto bad = [] {
        return reject("invalid_action_parameter", "An action parameter is invalid.");
    };
    for (const auto& [name, rule] : schema->second.parameters) {
        if (rule.required && !action.parameters.contains(name)) return bad();
    }
    for (const auto& [name, operand] : action.parameters) {
        const auto rule = schema->second.parameters.find(name);
        if (rule == schema->second.parameters.end()) return bad();
        if (rule->second.type ? operand.type != *rule->second.type : !scalar(operand.type)) {
            return bad();
        }
        if (auto valid = valid_operand(operand, scope); !valid) return valid;
        if (!scalar(operand.type)) {
            if (auto valid = valid_document(operand, schemas, nesting); !valid) return valid;
        }
    }
    // Setting a declared variable must keep its type.
    if (action.type == "variable.set") {
        const auto& name = action.parameters.at("name");
        if (name.source != ValueSource::literal) return bad();
        const auto found = scope.variables->find(std::get<std::string>(name.value));
        if (found == scope.variables->end() ||
            found->second.initial.type != action.parameters.at("value").type) {
            return reject("invalid_variable", "A variable is undeclared or has another type.");
        }
    }
    if (!action.store.empty()) {
        const auto found = scope.variables->find(action.store);
        if (!schema->second.result || found == scope.variables->end() ||
            found->second.initial.type != *schema->second.result) {
            return reject("invalid_variable", "The result cannot be stored in that variable.");
        }
    }
    if (action.condition) return valid_condition(*action.condition, scope, 1, nodes);
    return Outcome::success();
}

Outcome valid_event(const EventData& data, const ActionSchemas& schemas, std::size_t nesting) {
    if (data.reentry > ReentryPolicy::parallel) {
        return reject("invalid_event_policy", "The reentry policy is unknown.");
    }
    for (const auto& [name, variable] : data.variables) {
        const Operand& initial = variable.initial;
        if (blank(name) || !scalar(initial.type) || initial.source != ValueSource::literal ||
            !holds_type(initial.value, initial.type)) {
            return reject("invalid_variable", "A variable needs a name and a scalar value.");
        }
    }
    const Scope scope{&data.variables, std::nullopt};
    std::size_t nodes = 0;
    if (data.condition) {
        if (auto valid = valid_condition(*data.condition, scope, 1, nodes); !valid) return valid;
    }
    if (data.actions.empty() || data.actions.size() > max_event_actions) {
        return reject("invalid_action", "An event needs between 1 and 256 actions.");
    }
    std::set<std::string> ids;
    for (const auto& action : data.actions) {
        if (blank(action.id) || !ids.insert(action.id).second) {
            return reject("invalid_action", "Actions need unique IDs.");
        }
        if (auto valid = valid_action(action, schemas, scope, nesting, nodes); !valid) {
            return valid;
        }
    }
    return Outcome::success();
}

// References.

struct Known {
    const AssetRegistry& registry;
    const RuntimeDefinitions& runtime;
};

Outcome broken() {
    return reject("invalid_reference", "A referenced definition is missing or of another kind.");
}

bool is_kind(const AssetRegistry& registry, const AssetId& id, AssetKind kind) {
    const auto asset = registry.find(id);
    return asset && asset.value()->kind() == kind;
}

const RuntimeEvent* runtime_event(const RuntimeDefinitions& runtime, const AssetId& id) {
    for (const auto& event : runtime.events) {
        if (event.id == id) return &event;
    }
    return nullptr;
}

Outcome condition_references(const Condition& condition, const Known& known) {
    for (const auto& child : condition.children) {
        if (auto found = condition_references(child, known); !found) return found;
    }
    if (!condition.target || condition.target->source != ValueSource::literal) {
        return Outcome::success();
    }
    const AssetId id = std::get<AssetId>(condition.target->value);
    switch (condition.type) {
    case ConditionType::reputation: {
        const auto reputation = find_reputation_definition(known.registry, id);
        if (!reputation || (condition.level && !reputation.value()->level(*condition.level))) {
            return broken();
        }
        break;
    }
    case ConditionType::inventory:
        if (!is_kind(known.registry, id, AssetKind::item_definition)) return broken();
        break;
    case ConditionType::quest_state:
    case ConditionType::step_state:
    case ConditionType::objective_state:
        // Instances exist only at run time.
        if (!condition.instance && !is_kind(known.registry, id, AssetKind::quest_definition)) {
            return broken();
        }
        break;
    default: break;
    }
    return Outcome::success();
}

Outcome event_reference(const EventRef& reference, const Known& known) {
    const bool found = reference.scope == DefinitionScope::asset
                           ? is_kind(known.registry, reference.id, AssetKind::event_definition)
                           : runtime_event(known.runtime, reference.id) != nullptr;
    return found ? Outcome::success() : broken();
}

Outcome event_references(const EventData& data, const ActionSchemas& schemas, const Known& known);

Outcome trigger_references(const TriggerData& data, const Known& known) {
    if (data.condition) {
        if (auto found = condition_references(*data.condition, known); !found) return found;
    }
    return event_reference(data.event, known);
}

Outcome event_references(const EventData& data, const ActionSchemas& schemas, const Known& known) {
    if (data.condition) {
        if (auto found = condition_references(*data.condition, known); !found) return found;
    }
    for (const auto& action : data.actions) {
        if (action.condition) {
            if (auto found = condition_references(*action.condition, known); !found) return found;
        }
        const auto schema = schemas.find(action.type);
        if (schema == schemas.end()) return reject("unknown_action", "The action ID is unknown.");
        for (const auto& [name, operand] : action.parameters) {
            if (operand.source != ValueSource::literal) continue;
            const auto rule = schema->second.parameters.find(name);
            if (rule != schema->second.parameters.end() && rule->second.asset_kind) {
                const auto* id = std::get_if<AssetId>(&operand.value);
                if (id == nullptr || !is_kind(known.registry, *id, *rule->second.asset_kind)) {
                    return broken();
                }
            }
            if (operand.type == ValueType::event) {
                const auto nested = parse_event_data(std::get<Document>(operand.value).json);
                if (!nested) return broken();
                if (auto found = event_references(nested.value(), schemas, known); !found) {
                    return found;
                }
            }
            if (operand.type == ValueType::trigger) {
                auto nested = parse_trigger_data(std::get<Document>(operand.value).json);
                if (!nested) return broken();
                // A runtime target may be created by an earlier action.
                if (nested.value().event.scope == DefinitionScope::asset) {
                    if (auto found = trigger_references(nested.value(), known); !found) {
                        return found;
                    }
                }
            }
        }
    }
    return Outcome::success();
}

// Calls visit for every operand of an event.
template <typename Visit> bool each_operand(const Condition& condition, const Visit& visit) {
    for (const auto* operand : {&condition.subject, &condition.target, &condition.left,
                                &condition.right}) {
        if (*operand && !visit(**operand)) return false;
    }
    for (const auto& child : condition.children) {
        if (!each_operand(child, visit)) return false;
    }
    return true;
}

template <typename Visit> bool each_operand(const EventData& data, const Visit& visit) {
    if (data.condition && !each_operand(*data.condition, visit)) return false;
    for (const auto& action : data.actions) {
        if (action.condition && !each_operand(*action.condition, visit)) return false;
        for (const auto& [name, operand] : action.parameters) {
            if (!visit(operand)) return false;
        }
    }
    return true;
}

ValidationMessage diagnostic(const AssetDefinition& asset, const std::string& code,
                             const Error& error) {
    ValidationMessage message;
    message.code = code + error.code;
    message.message = error.message;
    message.asset_id = asset.id();
    message.object_type = asset.kind() == AssetKind::event_definition ? "EventDefinition"
                                                                      : "TriggerDefinition";
    return message;
}

} // namespace

Operand literal(EventValue value) {
    constexpr ValueType types[] = {ValueType::boolean, ValueType::integer, ValueType::number,
                                   ValueType::text,    ValueType::id,      ValueType::quest};
    const ValueType type = types[value.index()];
    return {type, ValueSource::literal, std::move(value), {}};
}

std::optional<ValueType> payload_field(TriggerCategory category, std::string_view name) noexcept {
    using C = TriggerCategory;
    const bool reputation = category >= C::reputation_value_changed &&
                            category <= C::reputation_threshold_crossed;
    const bool quest = category >= C::quest_available && category <= C::quest_abandoned;
    const bool progression =
        category >= C::experience_gained && category <= C::progression_reward_granted;
    const auto is = [name](std::string_view field) { return name == field; };
    const auto any = [category](std::initializer_list<C> list) {
        for (const C entry : list) {
            if (entry == category) return true;
        }
        return false;
    };
    if (category > C::sequence_completed) return std::nullopt;
    if (is("actor_id") && category != C::timer_expired && category != C::variable_changed) {
        return ValueType::id;
    }
    if (reputation) {
        if (is("target_id")) return ValueType::id;
        if (is("before") || is("after")) return ValueType::integer;
        if (is("before_level") || is("after_level")) return ValueType::text;
        if (category == C::reputation_threshold_crossed) {
            if (is("threshold")) return ValueType::integer;
            if (is("level")) return ValueType::text;
            if (is("rising")) return ValueType::boolean;
        }
        return std::nullopt;
    }
    if (quest) {
        if (is("instance_id") || is("definition_id")) return ValueType::id;
        if (category == C::quest_progressed) {
            if (is("before") || is("after")) return ValueType::integer;
        } else if (is("before") || is("after")) {
            return ValueType::text; // Quest status names.
        }
        if (is("step_id") &&
            any({C::quest_progressed, C::quest_objective_completed, C::quest_step_completed})) {
            return ValueType::text;
        }
        if (is("objective_id") && any({C::quest_progressed, C::quest_objective_completed})) {
            return ValueType::text;
        }
        return std::nullopt;
    }
    if (category == C::skill_node_learned) {
        if (is("tree_id")) return ValueType::id;
        if (is("node_id")) return ValueType::text;
        if (is("rank")) return ValueType::integer;
        return std::nullopt;
    }
    if (category == C::ability_learned) {
        if (is("ability_id")) return ValueType::id;
        return std::nullopt;
    }
    if (category == C::item_crafted || category == C::crafting_failed) {
        if (is("recipe_id")) return ValueType::id;
        if (is("reason") && category == C::crafting_failed) return ValueType::text;
        return std::nullopt;
    }
    if (category >= C::effect_applied && category <= C::effect_removed) {
        if (is("effect_id") || is("source_id")) return ValueType::id;
        if (category == C::effect_changed) {
            if (is("before") || is("after")) return ValueType::integer;
        } else if (is("stacks")) {
            return ValueType::integer;
        }
        if (is("reason") && category == C::effect_removed) return ValueType::text;
        return std::nullopt;
    }
    if (progression) {
        if (is("definition_id")) return ValueType::id;
        if (category == C::progression_reward_granted) {
            if (is("target_id")) return ValueType::id;
            if (is("reward_id") || is("type") || is("key")) return ValueType::text;
            if (is("level") || is("amount") || is("before") || is("after")) return ValueType::integer;
            return std::nullopt;
        }
        if (is("before") || is("after")) return ValueType::integer;
        if (is("source") && category == C::experience_gained) return ValueType::text;
        return std::nullopt;
    }
    if (is("source_id") &&
        !any({C::location_reached, C::game_started, C::map_loaded, C::variable_changed})) {
        return ValueType::id;
    }
    if (is("key") && any({C::area_entered, C::area_exited, C::object_interacted,
                          C::location_reached, C::timer_expired, C::dialogue_completed,
                          C::variable_changed, C::sequence_completed})) {
        return ValueType::text;
    }
    if (any({C::item_collected, C::item_used})) {
        if (is("item_id")) return ValueType::id;
        if (is("quantity")) return ValueType::integer;
    }
    if (is("definition_id") && category == C::entity_defeated) return ValueType::id;
    if (is("event_id") && category == C::event_completed) return ValueType::id;
    if (is("map_id") && category == C::map_loaded) return ValueType::id;
    return std::nullopt;
}

ActionSchemas standard_action_schemas() {
    using T = ValueType;
    const ActionParameter text{T::text}, id{T::id}, integer{T::integer}, boolean{T::boolean};
    const ActionParameter any{std::nullopt};
    const auto optional = [](ActionParameter parameter) {
        parameter.required = false;
        return parameter;
    };
    const auto asset = [](AssetKind kind) { return ActionParameter{T::id, true, kind}; };
    const auto item = asset(AssetKind::item_definition);
    const auto quest = asset(AssetKind::quest_definition);
    const auto map = asset(AssetKind::map);
    const auto sound = asset(AssetKind::sound_effect_definition);
    const auto music = asset(AssetKind::music_definition);
    const ActionParameter real{T::number};
    const auto animation = asset(AssetKind::animation);
    const auto reputation = asset(AssetKind::reputation_definition);
    const auto ability = asset(AssetKind::ability_definition);
    const auto spell = asset(AssetKind::spell_definition);

    return {
        {"message.show", {{{"text", text}}, {}}},
        {"dialogue.start", {{{"key", text}}, {}}},
        {"sequence.start", {{{"key", text}}, {}}},
        {"variable.set", {{{"name", text}, {"value", any}}, {}}},
        {"game.set", {{{"name", text}, {"value", any}}, {}}},
        {"world.set", {{{"key", text}, {"value", boolean}}, {}}},
        {"item.give", {{{"item", item}, {"quantity", integer}}, {}}},
        {"item.remove", {{{"item", item}, {"quantity", integer}}, {}}},
        {"inventory.set_limits",
         {{{"max_stacks", optional(integer)}, {"max_quantity", optional(integer)},
           {"max_weight", optional(integer)}}, {}}},
        {"entity.spawn", {{{"entity", id}, {"location", text}}, T::id}},
        {"entity.remove", {{{"entity", id}}, {}}},
        {"door.set", {{{"key", text}, {"open", boolean}}, {}}},
        {"map.change", {{{"map", map}, {"entry", optional(text)}}, {}}},
        {"statistic.change", {{{"statistic", text}, {"amount", integer}}, {}}},
        {"movement.set", {{{"capability", text}, {"enabled", boolean}}, {}}},
        {"reputation.change", {{{"target", reputation}, {"amount", integer}}, {}}},
        {"experience.award",
         {{{"amount", optional(integer)}, {"rule", optional(text)}, {"delivery", optional(id)}},
          {}}},
        {"ability.grant", {{{"ability", ability}}, {}}},
        {"spell.grant",
         {{{"spell", spell}, {"duration_ms", optional(integer)}, {"charges", optional(integer)},
           {"source", optional(id)}}, {}}},
        {"quest.offer", {{{"quest", quest}}, T::id}},
        {"quest.activate", {{{"instance", id}}, {}}},
        {"quest.progress",
         {{{"instance", id}, {"objective", text}, {"amount", optional(integer)}}, {}}},
        {"quest.report",
         {{{"type", text}, {"target", optional(id)}, {"key", optional(text)},
           {"count", optional(integer)}, {"delivery", optional(id)}}, {}}},
        {"quest.complete", {{{"instance", id}}, {}}},
        {"quest.fail", {{{"instance", id}}, {}}},
        {"quest.abandon", {{{"instance", id}}, {}}},
        {"quest.claim_rewards", {{{"instance", id}}, {}}},
        {"quest.create", {{{"quest", {T::quest}}}, T::id}},
        {"quest.add_step", {{{"instance", id}, {"step", {T::quest_step}}}, {}}},
        {"quest.add_objective",
         {{{"instance", id}, {"step", text}, {"objective", {T::quest_objective}}}, {}}},
        {"event.create", {{{"event", {T::event}}}, T::id}},
        {"event.remove", {{{"event", id}}, {}}},
        {"event.start", {{{"event", id}, {"runtime", optional(boolean)}}, {}}},
        {"trigger.create",
         {{{"trigger", {T::trigger}}, {"event", optional(id)}, {"owner", optional(id)},
           {"step", optional(text)}}, T::id}},
        {"trigger.enable", {{{"trigger", id}}, {}}},
        {"trigger.disable", {{{"trigger", id}}, {}}},
        {"trigger.remove", {{{"trigger", id}}, {}}},
        {"audio.play_sound",
         {{{"sound", sound}, {"volume", optional(real)}, {"pan", optional(real)}}, {}}},
        {"audio.play_music",
         {{{"music", music}, {"sync", optional(text)}, {"fade_ms", optional(integer)},
           {"restart", optional(boolean)}}, {}}},
        {"audio.stop_music", {{{"fade_ms", optional(integer)}}, {}}},
        {"audio.pause_music", {{}, {}}},
        {"audio.resume_music", {{}, {}}},
        {"audio.fade_music", {{{"volume", real}, {"duration_ms", integer}}, {}}},
        {"audio.set_tempo", {{{"bpm", real}}, {}}},
        {"audio.set_loop", {{{"start", integer}, {"end", integer}}, {}}},
        {"audio.set_bus_volume", {{{"bus", text}, {"volume", real}}, {}}},
        {"audio.set_bus_pan", {{{"bus", text}, {"pan", real}}, {}}},
        {"audio.set_bus_muted", {{{"bus", text}, {"muted", boolean}}, {}}},
        {"audio.set_effects",
         {{{"bus", text}, {"drive", optional(real)}, {"bits", optional(integer)},
           {"downsample", optional(integer)}, {"lowpass_hz", optional(real)},
           {"highpass_hz", optional(real)}, {"delay_ms", optional(real)},
           {"delay_feedback", optional(real)}, {"delay_mix", optional(real)},
           {"reverb_size", optional(real)}, {"reverb_mix", optional(real)}}, {}}},
        {"animation.play", {{{"entity", id}, {"animation", animation}}, {}}},
    };
}

Result<void> validate_condition(const Condition& condition) {
    std::size_t nodes = 0;
    if (auto valid = valid_condition(condition, {}, 1, nodes); !valid) return valid;
    const bool standalone = each_operand(condition, [](const Operand& operand) {
        return operand.source != ValueSource::payload;
    });
    return standalone ? Outcome::success()
                      : reject("invalid_condition", "There is no notification to read here.");
}

Result<void> validate_event_data(const EventData& data, const ActionSchemas& schemas) {
    return valid_event(data, schemas, 0);
}

Result<void> validate_trigger_data(const TriggerData& data) {
    if (data.category > TriggerCategory::sequence_completed ||
        data.policy > TriggerPolicy::repeatable ||
        data.persistence > TriggerPersistence::session ||
        data.event.scope > DefinitionScope::runtime) {
        return reject("invalid_trigger_policy", "A trigger setting is unknown.");
    }
    if (data.event.id.is_null()) return reject("invalid_reference", "A trigger needs an event.");
    const auto filter = [&](const std::optional<AssetId>& id, const char* field) {
        return !id || (!id->is_null() && payload_field(data.category, field));
    };
    if (!filter(data.actor, "actor_id") || !filter(data.source, "source_id")) {
        return reject("invalid_trigger_filter", "The notification cannot be filtered that way.");
    }
    for (const auto& [name, operand] : data.match) {
        if (name == "actor_id" || name == "source_id" || operand.source != ValueSource::literal ||
            !scalar(operand.type) || !holds_type(operand.value, operand.type) ||
            payload_field(data.category, name) != operand.type) {
            return reject("invalid_trigger_filter", "A filter does not fit the notification.");
        }
    }
    std::size_t nodes = 0;
    if (data.condition) {
        return valid_condition(*data.condition, {nullptr, data.category}, 1, nodes);
    }
    return Outcome::success();
}

Result<void> check_event_references(const EventData& data, const ActionSchemas& schemas,
                                    const AssetRegistry& registry,
                                    const RuntimeDefinitions& runtime) {
    return event_references(data, schemas, {registry, runtime});
}

Result<void> check_trigger_references(const TriggerData& data, const AssetRegistry& registry,
                                      const RuntimeDefinitions& runtime) {
    if (auto found = trigger_references(data, {registry, runtime}); !found) return found;
    const EventData* event = nullptr;
    std::shared_ptr<const AssetDefinition> held;
    if (data.event.scope == DefinitionScope::runtime) {
        event = &runtime_event(runtime, data.event.id)->data;
    } else {
        held = registry.find(data.event.id).value();
        if (const auto* asset = dynamic_cast<const EventDefinition*>(held.get())) {
            event = &asset->data();
        }
    }
    if (event == nullptr) return broken();
    const bool fits = each_operand(*event, [&](const Operand& operand) {
        return operand.source != ValueSource::payload ||
               payload_field(data.category, operand.name) == operand.type;
    });
    return fits ? Outcome::success()
                : reject("invalid_payload_field",
                         "The event uses a field the notification does not have.");
}

Result<void> validate_runtime_definitions(const RuntimeDefinitions& data,
                                          const ActionSchemas& schemas,
                                          const AssetRegistry& registry) {
    std::set<AssetId> ids;
    const auto unique = [&](const AssetId& id, const RuntimeOwner& owner) {
        return !id.is_null() && !owner.id.is_null() && !registry.find(id) && ids.insert(id).second;
    };
    const auto bad_id = [] {
        return reject("invalid_runtime_definition",
                      "Runtime definitions need an owner and an unused ID.");
    };
    for (const auto& event : data.events) {
        if (!unique(event.id, event.owner)) return bad_id();
        if (auto valid = validate_event_data(event.data, schemas); !valid) return valid;
        if (auto found = check_event_references(event.data, schemas, registry, data); !found) {
            return found;
        }
    }
    for (const auto& trigger : data.triggers) {
        if (!unique(trigger.id, trigger.owner)) return bad_id();
        if (auto valid = validate_trigger_data(trigger.data); !valid) return valid;
        if (auto found = check_trigger_references(trigger.data, registry, data); !found) {
            return found;
        }
        if (trigger.data.persistence == TriggerPersistence::saved &&
            trigger.data.event.scope == DefinitionScope::runtime &&
            !runtime_event(data, trigger.data.event.id)->persistent) {
            return reject("invalid_trigger_policy",
                          "A saved trigger cannot target an event that is not saved.");
        }
    }
    return Outcome::success();
}

Result<void> EventDefinition::validate(const ActionSchemas& schemas) const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::event_definition) {
        return reject("invalid_asset_kind", "An event needs the event_definition kind.");
    }
    return validate_event_data(data_, schemas);
}

Result<void> TriggerDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::trigger_definition) {
        return reject("invalid_asset_kind", "A trigger needs the trigger_definition kind.");
    }
    return validate_trigger_data(data_);
}

ValidationResult EventDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    if (!asset.metadata().validate()) return result;
    if (const auto* event = dynamic_cast<const EventDefinition*>(&asset)) {
        if (const auto valid = event->validate(schemas_); !valid) {
            result.add(diagnostic(asset, "asset.event.", valid.error()));
        }
    } else if (const auto* trigger = dynamic_cast<const TriggerDefinition*>(&asset)) {
        if (const auto valid = trigger->validate(); !valid) {
            result.add(diagnostic(asset, "asset.trigger.", valid.error()));
        }
    }
    return result;
}

ValidationResult EventReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        if (const auto* event = dynamic_cast<const EventDefinition*>(asset.get())) {
            if (!event->validate(schemas_)) continue;
            if (const auto found = check_event_references(event->data(), schemas_, registry);
                !found) {
                result.add(diagnostic(*asset, "asset.event.", found.error()));
            }
        } else if (const auto* trigger = dynamic_cast<const TriggerDefinition*>(asset.get())) {
            if (!trigger->validate()) continue;
            if (const auto found = check_trigger_references(trigger->data(), registry); !found) {
                result.add(diagnostic(*asset, "asset.trigger.", found.error()));
            }
        }
    }
    return result;
}

} // namespace retroforge::core
