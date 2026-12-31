#pragma once

// Event and trigger data only. Nothing here executes or dispatches.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/quest_definition.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

// The types from quest onward are nested definitions, held as JSON.
enum class ValueType : std::uint8_t {
    boolean, integer, number, text, id, quest, quest_step, quest_objective, event, trigger
};

// A nested definition. Reading stores it as compact JSON.
struct Document {
    std::string json;
    friend bool operator==(const Document&, const Document&) = default;
};

using EventValue = std::variant<bool, std::int64_t, double, std::string, AssetId, Document>;

enum class ValueSource : std::uint8_t {
    literal,
    variable, // A variable declared by the event.
    game,     // A game variable; its type is checked when it is read.
    payload   // A field of the notification that started the event.
};

struct Operand {
    ValueType type{ValueType::boolean};
    ValueSource source{ValueSource::literal};
    EventValue value{false}; // Literal only.
    std::string name;        // Every other source.

    friend bool operator==(const Operand&, const Operand&) = default;
};

[[nodiscard]] Operand literal(EventValue value); // The type follows the value (not Document).

enum class ConditionType : std::uint8_t {
    all,  // AND
    any,  // OR
    none_of, // NOT: exactly one child, written "not".
    reputation,      // target; minimum, maximum and/or level.
    quest_state,     // target; status.
    step_state,      // target; key is the step; progress.
    objective_state, // target; key is the objective; progress.
    inventory,       // target item; minimum and/or maximum units.
    statistic,       // key; minimum and/or maximum.
    compare,         // left compare right: variables and payload fields.
    world            // key: a flag the game answers for.
};

enum class Comparison : std::uint8_t {
    equal, not_equal, less, less_equal, greater, greater_equal
};

enum class ProgressState : std::uint8_t { active, completed };

struct Condition {
    ConditionType type{ConditionType::all};
    std::vector<Condition> children;
    std::optional<Operand> subject; // Whose state; unset means the actor.
    std::optional<Operand> target;
    bool instance{}; // target names a quest instance, not a definition.
    std::string key;
    std::optional<std::int64_t> minimum;
    std::optional<std::int64_t> maximum;
    std::optional<std::string> level;
    QuestStatus status{QuestStatus::completed};
    ProgressState progress{ProgressState::completed};
    Comparison comparison{Comparison::equal};
    std::optional<Operand> left;
    std::optional<Operand> right;

    friend bool operator==(const Condition&, const Condition&) = default;
};

inline constexpr std::size_t max_condition_depth = 32;
inline constexpr std::size_t max_condition_nodes = 256;
inline constexpr std::size_t max_event_actions = 256;
inline constexpr std::size_t max_definition_nesting = 4;

struct EventAction {
    std::string id;   // Unique within the event.
    std::string type; // A registered action ID, such as "item.give".
    std::map<std::string, Operand> parameters;
    std::optional<Condition> condition; // The action is skipped if false.
    std::uint64_t delay_ms{};           // Waited before the action.
    std::string store; // Variable receiving the action's result.

    friend bool operator==(const EventAction&, const EventAction&) = default;
};

struct EventVariable {
    Operand initial; // A scalar literal; its type is the variable's type.
    friend bool operator==(const EventVariable&, const EventVariable&) = default;
};

// What happens when the event is started while it is already running.
enum class ReentryPolicy : std::uint8_t { queue, skip, parallel };

struct EventData {
    std::map<std::string, EventVariable> variables;
    std::optional<Condition> condition;
    std::vector<EventAction> actions; // Run in order.
    ReentryPolicy reentry{ReentryPolicy::queue};

    friend bool operator==(const EventData&, const EventData&) = default;
};

enum class TriggerCategory : std::uint8_t {
    area_entered, area_exited, object_interacted, container_opened, item_collected, item_used,
    entity_defeated, location_reached, timer_expired, dialogue_completed, event_completed,
    game_started, map_loaded, variable_changed, reputation_value_changed,
    reputation_level_changed, reputation_threshold_crossed, quest_available, quest_activated,
    quest_progressed, quest_objective_completed, quest_step_completed, quest_completed,
    quest_failed, quest_abandoned, experience_gained, level_changed, progression_reward_granted,
    skill_node_learned, ability_learned, effect_applied, effect_changed, effect_ticked,
    effect_expired, effect_removed, item_crafted, crafting_failed,
    sequence_completed
};

// The type of a payload field, or nothing if the category does not carry it.
[[nodiscard]] std::optional<ValueType> payload_field(TriggerCategory category,
                                                     std::string_view name) noexcept;

enum class TriggerPolicy : std::uint8_t { once, repeatable };
// saved: enablement and one-shot state go into the save game.
enum class TriggerPersistence : std::uint8_t { saved, session };

enum class DefinitionScope : std::uint8_t { asset, runtime };

struct EventRef {
    DefinitionScope scope{DefinitionScope::asset};
    AssetId id{};
    friend bool operator==(const EventRef&, const EventRef&) = default;
};

struct TriggerData {
    TriggerCategory category{TriggerCategory::game_started};
    std::optional<AssetId> actor;  // Equals the "actor_id" field.
    std::optional<AssetId> source; // Equals the "source_id" field.
    std::map<std::string, Operand> match; // Other fields, each equal to a literal.
    std::optional<Condition> condition;
    TriggerPolicy policy{TriggerPolicy::once};
    TriggerPersistence persistence{TriggerPersistence::saved};
    bool enabled{true}; // Initial state.
    EventRef event;

    friend bool operator==(const TriggerData&, const TriggerData&) = default;
};

struct ActionParameter {
    std::optional<ValueType> type; // Unset accepts any scalar.
    bool required{true};
    std::optional<AssetKind> asset_kind; // Kind a literal ID must name.
};

struct ActionSchema {
    std::map<std::string, ActionParameter> parameters;
    std::optional<ValueType> result; // What "store" receives, if anything.
};

// Keyed by action ID. A game adds its own entries.
using ActionSchemas = std::map<std::string, ActionSchema>;
[[nodiscard]] ActionSchemas standard_action_schemas();

// Structure and types only; no other definitions are consulted.
[[nodiscard]] Result<void> validate_event_data(const EventData& data,
                                               const ActionSchemas& schemas);
[[nodiscard]] Result<void> validate_trigger_data(const TriggerData& data);

// A condition outside an event: no variable or payload operands.
[[nodiscard]] Result<void> validate_condition(const Condition& condition);
// The condition object used inside event definitions, as JSON text.
[[nodiscard]] Result<std::string> serialize_condition(const Condition& condition);
[[nodiscard]] Result<Condition> parse_condition(std::string_view serialized);

// Format version 1. Parsing does not validate.
[[nodiscard]] Result<std::string> serialize_event_data(const EventData& data);
[[nodiscard]] Result<EventData> parse_event_data(std::string_view serialized);
[[nodiscard]] Result<std::string> serialize_trigger_data(const TriggerData& data);
[[nodiscard]] Result<TriggerData> parse_trigger_data(std::string_view serialized);

// What created a runtime definition, such as a quest instance and step.
struct RuntimeOwner {
    AssetId id{};
    std::string step;
    friend bool operator==(const RuntimeOwner&, const RuntimeOwner&) = default;
};

struct RuntimeEvent {
    AssetId id{};
    RuntimeOwner owner;
    bool persistent{true};
    EventData data;
    friend bool operator==(const RuntimeEvent&, const RuntimeEvent&) = default;
};

struct RuntimeTrigger {
    AssetId id{};
    RuntimeOwner owner; // data.persistence says whether it is saved.
    TriggerData data;
    friend bool operator==(const RuntimeTrigger&, const RuntimeTrigger&) = default;
};

// Held by the playthrough, never entered into the asset registry.
struct RuntimeDefinitions {
    std::vector<RuntimeEvent> events;
    std::vector<RuntimeTrigger> triggers;
    friend bool operator==(const RuntimeDefinitions&, const RuntimeDefinitions&) = default;
};

[[nodiscard]] Result<std::string> serialize_runtime_definitions(const RuntimeDefinitions& data);
[[nodiscard]] Result<RuntimeDefinitions> parse_runtime_definitions(std::string_view serialized);

// The check_ functions expect data that has passed validation. They check
// literal references against the registry and the runtime definitions.
[[nodiscard]] Result<void> check_event_references(const EventData& data,
                                                  const ActionSchemas& schemas,
                                                  const AssetRegistry& registry,
                                                  const RuntimeDefinitions& runtime = {});
// Also checks that the event's payload fields exist in the trigger's category.
[[nodiscard]] Result<void> check_trigger_references(const TriggerData& data,
                                                    const AssetRegistry& registry,
                                                    const RuntimeDefinitions& runtime = {});
// Validates every definition, ID and reference.
[[nodiscard]] Result<void> validate_runtime_definitions(const RuntimeDefinitions& data,
                                                        const ActionSchemas& schemas,
                                                        const AssetRegistry& registry);

class EventDefinition final : public AssetDefinition {
public:
    EventDefinition(AssetMetadata metadata, EventData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const EventData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate(const ActionSchemas& schemas) const;

private:
    EventData data_;
};

class TriggerDefinition final : public AssetDefinition {
public:
    TriggerDefinition(AssetMetadata metadata, TriggerData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const TriggerData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    TriggerData data_;
};

// Validates event and trigger definitions.
class EventDefinitionValidator final : public IObjectValidator {
public:
    explicit EventDefinitionValidator(ActionSchemas schemas = standard_action_schemas())
        : schemas_(std::move(schemas)) {}
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;

private:
    ActionSchemas schemas_;
};

// Reports broken references of valid event and trigger definitions.
class EventReferenceValidator final : public IProjectValidator {
public:
    explicit EventReferenceValidator(ActionSchemas schemas = standard_action_schemas())
        : schemas_(std::move(schemas)) {}
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;

private:
    ActionSchemas schemas_;
};

class JsonEventDefinitionCodec final : public IAssetDefinitionCodec {
public:
    explicit JsonEventDefinitionCodec(ActionSchemas schemas = standard_action_schemas())
        : schemas_(std::move(schemas)) {}
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;

private:
    ActionSchemas schemas_;
};

class JsonTriggerDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
