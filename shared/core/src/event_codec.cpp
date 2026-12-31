#include <retroforge/core/event_definition.hpp>

#include <retroforge/core/json_asset_definition_codec.hpp>

#include <functional>

#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

constexpr std::uint64_t format_version = 1;

constexpr const char* type_names[] = {"boolean", "integer", "number",     "text",  "id",
                                      "quest",   "quest_step", "quest_objective", "event",
                                      "trigger"};
constexpr const char* source_names[] = {"value", "variable", "game", "payload"};
constexpr const char* condition_names[] = {
    "all",       "any",       "not",       "reputation", "quest_state", "step_state",
    "objective_state", "inventory", "statistic", "compare", "world"};
constexpr const char* comparison_names[] = {"equal",   "not_equal", "less",
                                            "less_equal", "greater", "greater_equal"};
constexpr const char* progress_names[] = {"active", "completed"};
constexpr const char* status_names[] = {"available", "active", "completed", "failed", "abandoned"};
constexpr const char* reentry_names[] = {"queue", "skip", "parallel"};
constexpr const char* category_names[] = {
    "area_entered", "area_exited", "object_interacted", "container_opened", "item_collected",
    "item_used", "entity_defeated", "location_reached", "timer_expired", "dialogue_completed",
    "event_completed", "game_started", "map_loaded", "variable_changed",
    "reputation_value_changed", "reputation_level_changed", "reputation_threshold_crossed",
    "quest_available", "quest_activated", "quest_progressed", "quest_objective_completed",
    "quest_step_completed", "quest_completed", "quest_failed", "quest_abandoned",
    "experience_gained", "level_changed", "progression_reward_granted",
    "skill_node_learned", "ability_learned",
    "effect_applied", "effect_changed", "effect_ticked", "effect_expired", "effect_removed",
    "item_crafted", "crafting_failed",
    "sequence_completed"};
constexpr const char* policy_names[] = {"once", "repeatable"};
constexpr const char* persistence_names[] = {"saved", "session"};
constexpr const char* scope_names[] = {"asset", "runtime"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_event_data", std::move(message)};
}

// Writing. An out-of-range enum or bad nested JSON throws.
template <typename Enum, std::size_t Size>
const char* name_of(Enum value, const char* const (&names)[Size]) {
    const auto index = static_cast<std::size_t>(value);
    if (index >= Size) throw std::out_of_range("unknown enum value");
    return names[index];
}

Json write_operand(const Operand& operand) {
    Json object = {{"type", name_of(operand.type, type_names)}};
    const char* source = name_of(operand.source, source_names);
    if (operand.source != ValueSource::literal) {
        object[source] = operand.name;
        return object;
    }
    std::visit(
        [&](const auto& held) {
            using Held = std::decay_t<decltype(held)>;
            if constexpr (std::is_same_v<Held, AssetId>) {
                object[source] = held.to_string();
            } else if constexpr (std::is_same_v<Held, Document>) {
                object[source] = Json::parse(held.json);
            } else {
                object[source] = held;
            }
        },
        operand.value);
    return object;
}

Json write_condition(const Condition& condition) {
    Json object = {{"type", name_of(condition.type, condition_names)}};
    if (!condition.children.empty()) {
        Json children = Json::array();
        for (const auto& child : condition.children) children.push_back(write_condition(child));
        object["children"] = std::move(children);
    }
    if (condition.subject) object["subject"] = write_operand(*condition.subject);
    if (condition.target) object["target"] = write_operand(*condition.target);
    if (condition.instance) object["instance"] = true;
    if (!condition.key.empty()) object["key"] = condition.key;
    if (condition.minimum) object["minimum"] = *condition.minimum;
    if (condition.maximum) object["maximum"] = *condition.maximum;
    if (condition.level) object["level"] = *condition.level;
    if (condition.type == ConditionType::quest_state) {
        object["status"] = name_of(condition.status, status_names);
    }
    if (condition.type == ConditionType::step_state ||
        condition.type == ConditionType::objective_state) {
        object["progress"] = name_of(condition.progress, progress_names);
    }
    if (condition.type == ConditionType::compare) {
        object["compare"] = name_of(condition.comparison, comparison_names);
    }
    if (condition.left) object["left"] = write_operand(*condition.left);
    if (condition.right) object["right"] = write_operand(*condition.right);
    return object;
}

Json write_operands(const std::map<std::string, Operand>& operands) {
    Json object = Json::object();
    for (const auto& [name, operand] : operands) object[name] = write_operand(operand);
    return object;
}

Json write_event(const EventData& data) {
    Json variables = Json::object();
    for (const auto& [name, variable] : data.variables) {
        variables[name] = write_operand(variable.initial);
    }
    Json actions = Json::array();
    for (const auto& action : data.actions) {
        Json object = {{"id", action.id},
                       {"type", action.type},
                       {"parameters", write_operands(action.parameters)}};
        if (action.condition) object["condition"] = write_condition(*action.condition);
        if (action.delay_ms != 0) object["delay_ms"] = action.delay_ms;
        if (!action.store.empty()) object["store"] = action.store;
        actions.push_back(std::move(object));
    }
    Json object = {{"reentry", name_of(data.reentry, reentry_names)},
                   {"variables", std::move(variables)},
                   {"actions", std::move(actions)}};
    if (data.condition) object["condition"] = write_condition(*data.condition);
    return object;
}

Json write_trigger(const TriggerData& data) {
    Json object = {
        {"category", name_of(data.category, category_names)},
        {"policy", name_of(data.policy, policy_names)},
        {"persistence", name_of(data.persistence, persistence_names)},
        {"enabled", data.enabled},
        {"event",
         {{"scope", name_of(data.event.scope, scope_names)}, {"id", data.event.id.to_string()}}}};
    if (data.actor) object["actor"] = data.actor->to_string();
    if (data.source) object["source"] = data.source->to_string();
    if (!data.match.empty()) object["match"] = write_operands(data.match);
    if (data.condition) object["condition"] = write_condition(*data.condition);
    return object;
}

// Reading. Unknown members fail, so a misspelt setting is never ignored.
bool only(const Json& object, std::initializer_list<std::string_view> allowed) {
    if (!object.is_object()) return false;
    for (const auto& [key, value] : object.items()) {
        bool found = false;
        for (const auto name : allowed) found = found || key == name;
        if (!found) return false;
    }
    return true;
}

bool read(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

bool read(const Json& object, const char* key, bool& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_boolean()) return false;
    output = it->get<bool>();
    return true;
}

bool signed_value(const Json& value, std::int64_t& output) {
    if (!value.is_number_integer() ||
        (value.is_number_unsigned() &&
         value.get<std::uint64_t>() >
             static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))) {
        return false;
    }
    output = value.get<std::int64_t>();
    return true;
}

bool read(const Json& object, const char* key, std::optional<std::int64_t>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    std::int64_t value{};
    if (!signed_value(*it, value)) return false;
    output = value;
    return true;
}

bool parse_id(const Json& value, AssetId& output) {
    if (!value.is_string()) return false;
    const auto id = AssetId::parse(value.get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read(const Json& object, const char* key, std::optional<AssetId>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    AssetId id;
    if (!parse_id(*it, id)) return false;
    output = id;
    return true;
}

// An absent member keeps the default unless it is required.
template <typename Enum, std::size_t Size>
bool read_name(const Json& object, const char* key, const char* const (&names)[Size],
               Enum& output, bool required = false) {
    const auto it = object.find(key);
    if (it == object.end()) return !required;
    if (!it->is_string()) return false;
    for (std::size_t index = 0; index < Size; ++index) {
        if (it->template get<std::string>() == names[index]) {
            output = static_cast<Enum>(index);
            return true;
        }
    }
    return false;
}

// Bounds recursion; dump() of a hostile document must not overflow the stack.
bool shallow(const Json& value, std::size_t depth = 0) {
    if (depth > 128) return false;
    if (value.is_structured()) {
        for (const auto& child : value) {
            if (!shallow(child, depth + 1)) return false;
        }
    }
    return true;
}

bool read_operand(const Json& object, Operand& operand) {
    if (!only(object, {"type", "value", "variable", "game", "payload"}) || object.size() != 2 ||
        !read_name(object, "type", type_names, operand.type, true)) {
        return false;
    }
    for (std::size_t index = 1; index < std::size(source_names); ++index) {
        if (!object.contains(source_names[index])) continue;
        operand.source = static_cast<ValueSource>(index);
        return read(object, source_names[index], operand.name);
    }
    const auto it = object.find("value");
    if (it == object.end()) return false;
    switch (operand.type) {
    case ValueType::boolean:
        if (!it->is_boolean()) return false;
        operand.value = it->get<bool>();
        return true;
    case ValueType::integer: {
        std::int64_t value{};
        if (!signed_value(*it, value)) return false;
        operand.value = value;
        return true;
    }
    case ValueType::number:
        if (!it->is_number()) return false;
        operand.value = it->get<double>();
        return true;
    case ValueType::text:
        if (!it->is_string()) return false;
        operand.value = it->get<std::string>();
        return true;
    case ValueType::id: {
        AssetId id;
        if (!parse_id(*it, id)) return false;
        operand.value = id;
        return true;
    }
    default:
        if (!it->is_object()) return false;
        operand.value = Document{it->dump()};
        return true;
    }
}

bool read_operand(const Json& object, const char* key, std::optional<Operand>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    output.emplace();
    return read_operand(*it, *output);
}

bool read_condition(const Json& object, Condition& condition, std::size_t depth) {
    if (depth > max_condition_depth ||
        !only(object, {"type", "children", "subject", "target", "instance", "key", "minimum",
                       "maximum", "level", "status", "progress", "compare", "left", "right"}) ||
        !read_name(object, "type", condition_names, condition.type, true)) {
        return false;
    }
    if (const auto it = object.find("children"); it != object.end()) {
        if (!it->is_array() || it->size() > max_condition_nodes) return false;
        for (const auto& entry : *it) {
            Condition child;
            if (!read_condition(entry, child, depth + 1)) return false;
            condition.children.push_back(std::move(child));
        }
    }
    if (object.contains("level")) {
        condition.level.emplace();
        if (!read(object, "level", *condition.level)) return false;
    }
    return read_operand(object, "subject", condition.subject) &&
           read_operand(object, "target", condition.target) &&
           read(object, "instance", condition.instance) && read(object, "key", condition.key) &&
           read(object, "minimum", condition.minimum) &&
           read(object, "maximum", condition.maximum) &&
           read_name(object, "status", status_names, condition.status) &&
           read_name(object, "progress", progress_names, condition.progress) &&
           read_name(object, "compare", comparison_names, condition.comparison) &&
           read_operand(object, "left", condition.left) &&
           read_operand(object, "right", condition.right);
}

bool read_condition(const Json& object, std::optional<Condition>& output) {
    const auto it = object.find("condition");
    if (it == object.end()) return true;
    output.emplace();
    return read_condition(*it, *output, 1);
}

bool read_operands(const Json& object, const char* key, std::map<std::string, Operand>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_object()) return false;
    for (const auto& [name, value] : it->items()) {
        if (!read_operand(value, output[name])) return false;
    }
    return true;
}

bool read_action(const Json& object, EventAction& action) {
    if (!only(object, {"id", "type", "parameters", "condition", "delay_ms", "store"})) {
        return false;
    }
    if (const auto it = object.find("delay_ms"); it != object.end()) {
        if (!it->is_number_unsigned()) return false;
        action.delay_ms = it->get<std::uint64_t>();
    }
    return read(object, "id", action.id) && read(object, "type", action.type) &&
           read(object, "store", action.store) &&
           read_operands(object, "parameters", action.parameters) &&
           read_condition(object, action.condition);
}

bool read_event(const Json& object, EventData& data) {
    if (!only(object, {"reentry", "variables", "actions", "condition"}) ||
        !read_name(object, "reentry", reentry_names, data.reentry) ||
        !read_condition(object, data.condition)) {
        return false;
    }
    std::map<std::string, Operand> variables;
    if (!read_operands(object, "variables", variables)) return false;
    for (auto& [name, operand] : variables) data.variables[name] = {std::move(operand)};
    if (const auto it = object.find("actions"); it != object.end()) {
        if (!it->is_array() || it->size() > max_event_actions) return false;
        for (const auto& entry : *it) {
            EventAction action;
            if (!read_action(entry, action)) return false;
            data.actions.push_back(std::move(action));
        }
    }
    return true;
}

bool read_trigger(const Json& object, TriggerData& data) {
    if (!only(object, {"category", "actor", "source", "match", "condition", "policy",
                       "persistence", "enabled", "event"})) {
        return false;
    }
    const auto event = object.find("event");
    if (event == object.end() || !only(*event, {"scope", "id"}) || !event->contains("id") ||
        !parse_id(event->at("id"), data.event.id) ||
        !read_name(*event, "scope", scope_names, data.event.scope)) {
        return false;
    }
    return read_name(object, "category", category_names, data.category, true) &&
           read_name(object, "policy", policy_names, data.policy) &&
           read_name(object, "persistence", persistence_names, data.persistence) &&
           read(object, "enabled", data.enabled) && read(object, "actor", data.actor) &&
           read(object, "source", data.source) && read_operands(object, "match", data.match) &&
           read_condition(object, data.condition);
}

Result<std::string> dumped(const std::function<Json()>& write) {
    try {
        return Result<std::string>::success(write().dump(2));
    } catch (const std::exception&) {
        return Result<std::string>::failure(unreadable("The data cannot be written."));
    }
}

// A standalone document: {"format_version": 1, "<member>": {...}}.
template <typename Data, typename Reader>
Result<Data> parse_versioned(std::string_view text, const char* member, Reader reader) {
    const Json document = Json::parse(text.begin(), text.end(), nullptr, false);
    Data data;
    if (!only(document, {"format_version", member}) || !shallow(document) ||
        !document.contains("format_version") || !document.contains(member)) {
        return Result<Data>::failure(unreadable("The document is malformed."));
    }
    if (const auto& version = document.at("format_version");
        !version.is_number_unsigned() || version.get<std::uint64_t>() != format_version) {
        return Result<Data>::failure({ErrorCategory::serialization, "unsupported_format_version",
                                      "This build does not support the format version."});
    }
    if (!reader(document.at(member), data)) {
        return Result<Data>::failure(unreadable("A field is invalid."));
    }
    return Result<Data>::success(std::move(data));
}

Json versioned(const char* member, Json body) {
    return {{"format_version", format_version}, {member, std::move(body)}};
}

bool read_owner(const Json& entry, AssetId& id, RuntimeOwner& owner) {
    const auto it = entry.find("owner");
    return entry.contains("id") && parse_id(entry.at("id"), id) && it != entry.end() &&
           only(*it, {"id", "step"}) && it->contains("id") && parse_id(it->at("id"), owner.id) &&
           read(*it, "step", owner.step);
}

Json write_owner(const RuntimeOwner& owner) {
    return {{"id", owner.id.to_string()}, {"step", owner.step}};
}

bool read_runtime(const Json& object, RuntimeDefinitions& data) {
    if (!only(object, {"events", "triggers"}) || !object.contains("events") ||
        !object.contains("triggers") || !object.at("events").is_array() ||
        !object.at("triggers").is_array()) {
        return false;
    }
    for (const auto& entry : object.at("events")) {
        RuntimeEvent event;
        if (!only(entry, {"id", "owner", "persistent", "event"}) || !entry.contains("event") ||
            !read_owner(entry, event.id, event.owner) ||
            !read(entry, "persistent", event.persistent) ||
            !read_event(entry.at("event"), event.data)) {
            return false;
        }
        data.events.push_back(std::move(event));
    }
    for (const auto& entry : object.at("triggers")) {
        RuntimeTrigger trigger;
        if (!only(entry, {"id", "owner", "trigger"}) || !entry.contains("trigger") ||
            !read_owner(entry, trigger.id, trigger.owner) ||
            !read_trigger(entry.at("trigger"), trigger.data)) {
            return false;
        }
        data.triggers.push_back(std::move(trigger));
    }
    return true;
}

// The common asset document with one more member.
Result<std::string> write_asset(const AssetDefinition& definition, AssetKind kind,
                                const char* member, const std::function<Json()>& body) {
    const auto envelope = JsonAssetDefinitionCodec{kind}.serialize(definition);
    if (!envelope) return envelope;
    return dumped([&] {
        Json document = Json::parse(envelope.value());
        document["asset"][member] = body();
        return document;
    });
}

template <typename Data, typename Reader>
Result<std::pair<AssetMetadata, Data>> read_asset(std::string_view text, AssetKind kind,
                                                  const char* member, Reader reader) {
    using Read = Result<std::pair<AssetMetadata, Data>>;
    const Json document = Json::parse(text.begin(), text.end(), nullptr, false);
    if (document.is_discarded() || !shallow(document)) {
        return Read::failure(unreadable("The document is malformed."));
    }
    const auto envelope = JsonAssetDefinitionCodec{kind}.deserialize(text);
    if (!envelope) return Read::failure(envelope.error());
    const Json& asset = document.at("asset");
    Data data;
    if (!asset.contains(member) || !reader(asset.at(member), data)) {
        return Read::failure(unreadable("A field is missing or invalid."));
    }
    return Read::success({envelope.value()->metadata(), std::move(data)});
}

} // namespace

Result<std::string> serialize_condition(const Condition& condition) {
    return dumped([&] { return write_condition(condition); });
}

Result<Condition> parse_condition(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    Condition condition;
    if (document.is_discarded() || !shallow(document) || !read_condition(document, condition, 1)) {
        return Result<Condition>::failure(unreadable("A condition is invalid."));
    }
    return Result<Condition>::success(std::move(condition));
}

Result<std::string> serialize_event_data(const EventData& data) {
    return dumped([&] { return versioned("event", write_event(data)); });
}

Result<std::string> serialize_trigger_data(const TriggerData& data) {
    return dumped([&] { return versioned("trigger", write_trigger(data)); });
}

Result<std::string> serialize_runtime_definitions(const RuntimeDefinitions& data) {
    return dumped([&] {
        Json events = Json::array();
        for (const auto& event : data.events) {
            events.push_back({{"id", event.id.to_string()},
                              {"owner", write_owner(event.owner)},
                              {"persistent", event.persistent},
                              {"event", write_event(event.data)}});
        }
        Json triggers = Json::array();
        for (const auto& trigger : data.triggers) {
            triggers.push_back({{"id", trigger.id.to_string()},
                                {"owner", write_owner(trigger.owner)},
                                {"trigger", write_trigger(trigger.data)}});
        }
        return versioned("definitions", {{"events", std::move(events)},
                                         {"triggers", std::move(triggers)}});
    });
}

// Nested documents are stored bare (without the version wrapper).
Result<EventData> parse_event_data(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (document.is_object() && !document.contains("format_version")) {
        EventData data;
        if (shallow(document) && read_event(document, data)) {
            return Result<EventData>::success(std::move(data));
        }
        return Result<EventData>::failure(unreadable("A field is invalid."));
    }
    return parse_versioned<EventData>(serialized, "event", read_event);
}

Result<TriggerData> parse_trigger_data(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (document.is_object() && !document.contains("format_version")) {
        TriggerData data;
        if (shallow(document) && read_trigger(document, data)) {
            return Result<TriggerData>::success(std::move(data));
        }
        return Result<TriggerData>::failure(unreadable("A field is invalid."));
    }
    return parse_versioned<TriggerData>(serialized, "trigger", read_trigger);
}

Result<RuntimeDefinitions> parse_runtime_definitions(std::string_view serialized) {
    return parse_versioned<RuntimeDefinitions>(serialized, "definitions", read_runtime);
}

AssetKind JsonEventDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::event_definition;
}

Result<std::string> JsonEventDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* event = dynamic_cast<const EventDefinition*>(&definition);
    if (event == nullptr || !event->validate(schemas_)) {
        return Result<std::string>::failure(unreadable("Not a valid event definition."));
    }
    return write_asset(definition, supported_kind(), "event",
                       [&] { return write_event(event->data()); });
}

Result<Definition> JsonEventDefinitionCodec::deserialize(std::string_view serialized) const {
    auto read = read_asset<EventData>(serialized, supported_kind(), "event", read_event);
    if (!read) return Result<Definition>::failure(read.error());
    auto event = std::make_shared<EventDefinition>(std::move(read.value().first),
                                                   std::move(read.value().second));
    if (const auto valid = event->validate(schemas_); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(event));
}

AssetKind JsonTriggerDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::trigger_definition;
}

Result<std::string> JsonTriggerDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* trigger = dynamic_cast<const TriggerDefinition*>(&definition);
    if (trigger == nullptr || !trigger->validate()) {
        return Result<std::string>::failure(unreadable("Not a valid trigger definition."));
    }
    return write_asset(definition, supported_kind(), "trigger",
                       [&] { return write_trigger(trigger->data()); });
}

Result<Definition> JsonTriggerDefinitionCodec::deserialize(std::string_view serialized) const {
    auto read = read_asset<TriggerData>(serialized, supported_kind(), "trigger", read_trigger);
    if (!read) return Result<Definition>::failure(read.error());
    auto trigger = std::make_shared<TriggerDefinition>(std::move(read.value().first),
                                                       std::move(read.value().second));
    if (const auto valid = trigger->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(trigger));
}

} // namespace retroforge::core
