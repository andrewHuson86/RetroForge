#include <retroforge/core/event_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/reputation_definition.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

using namespace retroforge::core;

namespace {

AssetId new_id() { return AssetId::generate().value(); }

AssetMetadata metadata(AssetKind kind) {
    AssetMetadata info;
    info.id = new_id();
    info.kind = kind;
    info.display_name = "Test";
    return info;
}

Condition flag(const std::string& key) {
    Condition result;
    result.type = ConditionType::world;
    result.key = key;
    return result;
}

Condition group(ConditionType type, std::vector<Condition> children) {
    Condition result;
    result.type = type;
    result.children = std::move(children);
    return result;
}

Operand from(ValueSource source, ValueType type, const std::string& name) {
    return {type, source, false, name};
}

EventAction message(const std::string& id = "say") {
    EventAction action;
    action.id = id;
    action.type = "message.show";
    action.parameters["text"] = literal(std::string{"Hello"});
    return action;
}

EventData greeting() {
    EventData data;
    data.actions = {message()};
    return data;
}

TriggerData on_start(const AssetId& event) {
    TriggerData data;
    data.event.id = event;
    return data;
}

bool valid(const EventData& data) {
    return validate_event_data(data, standard_action_schemas()).has_value();
}

} // namespace

TEST_CASE("Event and trigger assets round trip", "[event]") {
    EventData data = greeting();
    data.reentry = ReentryPolicy::skip;
    data.variables["count"] = {literal(std::int64_t{2})};
    data.variables["quest"] = {literal(new_id())};
    Condition compare;
    compare.type = ConditionType::compare;
    compare.comparison = Comparison::greater;
    compare.left = from(ValueSource::variable, ValueType::integer, "count");
    compare.right = literal(std::int64_t{1});
    Condition step;
    step.type = ConditionType::step_state;
    step.target = from(ValueSource::payload, ValueType::id, "instance_id");
    step.instance = true;
    step.key = "talk";
    step.progress = ProgressState::active;
    data.condition = group(ConditionType::all,
                           {compare, group(ConditionType::none_of, {flag("night")}),
                            group(ConditionType::any, {step, flag("day")})});
    data.actions[0].delay_ms = 500;
    data.actions[0].condition = flag("open");

    const JsonEventDefinitionCodec codec;
    const EventDefinition event{metadata(AssetKind::event_definition), data};
    const auto written = codec.serialize(event);
    REQUIRE(written);
    const auto read = codec.deserialize(written.value());
    REQUIRE(read);
    CHECK(dynamic_cast<const EventDefinition&>(*read.value()).data() == data);

    TriggerData trigger = on_start(event.id());
    trigger.category = TriggerCategory::quest_step_completed;
    trigger.actor = new_id();
    trigger.match["step_id"] = literal(std::string{"talk"});
    trigger.policy = TriggerPolicy::repeatable;
    trigger.persistence = TriggerPersistence::session;
    trigger.enabled = false;
    const JsonTriggerDefinitionCodec triggers;
    const TriggerDefinition asset{metadata(AssetKind::trigger_definition), trigger};
    const auto text = triggers.serialize(asset);
    REQUIRE(text);
    const auto loaded = triggers.deserialize(text.value());
    REQUIRE(loaded);
    CHECK(dynamic_cast<const TriggerDefinition&>(*loaded.value()).data() == trigger);
}

TEST_CASE("Malformed event documents and versions are rejected", "[event]") {
    const std::string body = R"("event":{"actions":[{"id":"a","type":"audio.stop_music"}]}})";
    REQUIRE(parse_event_data(R"({"format_version":1,)" + body));
    const auto newer = parse_event_data(R"({"format_version":2,)" + body);
    REQUIRE_FALSE(newer);
    CHECK(newer.error().code == "unsupported_format_version");
    CHECK_FALSE(parse_event_data("not json"));
    CHECK_FALSE(parse_event_data(R"({"format_version":1,"event":{"reentry":"never"}})"));
    CHECK_FALSE(parse_event_data(R"({"format_version":1,"event":{"acitons":[]}})"));
    CHECK_FALSE(parse_event_data(
        R"({"format_version":1,"event":{"condition":{"type":"xor"}}})"));
    CHECK_FALSE(parse_event_data(
        R"({"format_version":1,"event":{"variables":{"v":{"type":"integer","value":"1"}}}})"));
    CHECK_FALSE(parse_trigger_data(R"({"format_version":1,"trigger":{"category":"game_started"}})"));
    CHECK_FALSE(JsonEventDefinitionCodec{}.deserialize("{}"));

    std::string deep = R"({"type":"world","key":"k"})";
    for (int i = 0; i < 1000; ++i) deep = R"({"type":"not","children":[)" + deep + "]}";
    CHECK_FALSE(parse_event_data(R"({"format_version":1,"event":{"condition":)" + deep + "}}"));
}

TEST_CASE("Logical conditions must be well formed", "[event]") {
    EventData data = greeting();
    for (const auto& bad :
         {group(ConditionType::all, {}), group(ConditionType::any, {}),
          group(ConditionType::none_of, {flag("a"), flag("b")}), flag(" ")}) {
        data.condition = bad;
        CHECK_FALSE(valid(data));
    }
    Condition leaf = flag("a");
    leaf.children = {flag("b")};
    data.condition = leaf;
    CHECK_FALSE(valid(data));
    Condition deep = flag("a");
    for (std::size_t i = 0; i < max_condition_depth; ++i) {
        deep = group(ConditionType::none_of, {deep});
    }
    data.condition = deep;
    CHECK_FALSE(valid(data));
    Condition ordering;
    ordering.type = ConditionType::compare;
    ordering.comparison = Comparison::less;
    ordering.left = literal(std::string{"a"});
    ordering.right = literal(std::string{"b"});
    data.condition = ordering;
    CHECK_FALSE(valid(data));
}

TEST_CASE("Action parameters and variables are typed", "[event]") {
    EventData data = greeting();
    REQUIRE(valid(data));
    CHECK_FALSE(valid(EventData{}));
    data.actions.push_back(message());
    CHECK_FALSE(valid(data)); // Duplicate action ID.

    data = greeting();
    data.actions[0].type = "unknown";
    CHECK_FALSE(valid(data));
    data = greeting();
    data.actions[0].parameters["text"] = literal(true);
    CHECK_FALSE(valid(data));
    data = greeting();
    data.actions[0].parameters["extra"] = literal(true);
    CHECK_FALSE(valid(data));
    data = greeting();
    data.actions[0].parameters.clear();
    CHECK_FALSE(valid(data));
    data = greeting();
    data.actions[0].parameters["text"] = from(ValueSource::variable, ValueType::text, "missing");
    CHECK_FALSE(valid(data));
    data = greeting();
    data.actions[0].store = "result";
    CHECK_FALSE(valid(data));

    data = greeting();
    data.variables["n"] = {literal(std::int64_t{0})};
    data.actions[0].type = "variable.set";
    data.actions[0].parameters = {{"name", literal(std::string{"n"})},
                                  {"value", literal(std::int64_t{1})}};
    CHECK(valid(data));
    data.actions[0].parameters["value"] = literal(true);
    CHECK_FALSE(valid(data));

    ActionSchemas custom = standard_action_schemas();
    custom["weather.set"] = {{{"kind", {ValueType::text}}}, {}};
    data = greeting();
    data.actions[0].type = "weather.set";
    data.actions[0].parameters = {{"kind", literal(std::string{"rain"})}};
    CHECK(validate_event_data(data, custom));
}

TEST_CASE("Nested runtime definitions are validated", "[event]") {
    EventData data = greeting();
    data.actions[0].type = "quest.create";
    const auto quest = [](const char* json) {
        return Operand{ValueType::quest, ValueSource::literal, Document{json}, {}};
    };
    data.actions[0].parameters = {
        {"quest", quest(R"({"steps":[{"id":"s","objectives":[{"id":"o","type":"dialogue","key":"k"}]}]})")}};
    CHECK(valid(data));
    const auto written = serialize_event_data(data);
    REQUIRE(written);
    REQUIRE(parse_event_data(written.value()));
    CHECK(parse_event_data(written.value()).value() == data);
    data.actions[0].parameters["quest"] = quest(R"({"steps":[]})");
    CHECK_FALSE(valid(data));
    data.actions[0].parameters["quest"] = quest("{");
    CHECK_FALSE(valid(data));
}

TEST_CASE("Trigger filters and policies fit the notification", "[event]") {
    TriggerData data = on_start(new_id());
    REQUIRE(validate_trigger_data(data));
    data.source = new_id();
    CHECK_FALSE(validate_trigger_data(data)); // A game start has no source.
    data.category = TriggerCategory::object_interacted;
    data.match["key"] = literal(std::string{"lever"});
    CHECK(validate_trigger_data(data));
    data.match["key"] = literal(true);
    CHECK_FALSE(validate_trigger_data(data));
    data.match = {{"after", literal(std::int64_t{1})}};
    CHECK_FALSE(validate_trigger_data(data));

    data = on_start(new_id());
    data.policy = static_cast<TriggerPolicy>(7);
    CHECK_FALSE(validate_trigger_data(data));
    CHECK_FALSE(validate_trigger_data(on_start({})));

    data = on_start(new_id());
    data.category = TriggerCategory::reputation_value_changed;
    Condition rose;
    rose.type = ConditionType::compare;
    rose.comparison = Comparison::greater;
    rose.left = from(ValueSource::payload, ValueType::integer, "after");
    rose.right = from(ValueSource::payload, ValueType::integer, "before");
    data.condition = rose;
    CHECK(validate_trigger_data(data));
    data.category = TriggerCategory::game_started;
    CHECK_FALSE(validate_trigger_data(data));
}

TEST_CASE("References are checked against assets and runtime definitions", "[event]") {
    AssetRegistry registry;
    ReputationData standing;
    standing.maximum = 10;
    standing.levels = {{"known", "Known", 0, 10}};
    const auto reputation = std::make_shared<ReputationDefinition>(
        metadata(AssetKind::reputation_definition), standing);
    const auto item =
        std::make_shared<ItemDefinition>(metadata(AssetKind::item_definition), ItemData{});
    REQUIRE(registry.register_asset(reputation));
    REQUIRE(registry.register_asset(item));
    const auto schemas = standard_action_schemas();

    EventData data = greeting();
    Condition known;
    known.type = ConditionType::reputation;
    known.target = literal(reputation->id());
    known.level = "known";
    data.condition = known;
    CHECK(check_event_references(data, schemas, registry));
    data.condition->level = "hated";
    CHECK_FALSE(check_event_references(data, schemas, registry));
    data.condition->level = "known";
    data.condition->target = literal(item->id());
    CHECK_FALSE(check_event_references(data, schemas, registry));
    data.condition.reset();
    data.actions[0].type = "item.give";
    data.actions[0].parameters = {{"item", literal(new_id())},
                                  {"quantity", literal(std::int64_t{1})}};
    CHECK_FALSE(check_event_references(data, schemas, registry));

    // Runtime-owned definitions stay out of the registry.
    RuntimeDefinitions runtime;
    runtime.events.push_back({new_id(), {new_id(), "talk"}, true, greeting()});
    TriggerData trigger = on_start(runtime.events[0].id);
    trigger.event.scope = DefinitionScope::runtime;
    runtime.triggers.push_back({new_id(), {new_id(), {}}, trigger});
    CHECK(validate_runtime_definitions(runtime, schemas, registry));
    CHECK(registry.size() == 2);
    const auto text = serialize_runtime_definitions(runtime);
    REQUIRE(text);
    const auto loaded = parse_runtime_definitions(text.value());
    REQUIRE(loaded);
    CHECK(loaded.value() == runtime);

    runtime.events[0].persistent = false;
    CHECK_FALSE(validate_runtime_definitions(runtime, schemas, registry));
    runtime.events[0].persistent = true;
    runtime.events[0].data.actions[0].parameters["text"] =
        from(ValueSource::payload, ValueType::text, "key");
    CHECK_FALSE(validate_runtime_definitions(runtime, schemas, registry));
    runtime.events.clear();
    CHECK_FALSE(validate_runtime_definitions(runtime, schemas, registry));

    // The project validator reports a trigger whose event asset is missing.
    REQUIRE(registry.register_asset(std::make_shared<TriggerDefinition>(
        metadata(AssetKind::trigger_definition), on_start(new_id()))));
    CHECK(EventReferenceValidator{}.validate(registry).has_errors());
}
