#include <retroforge/engine/event_interpreter.hpp>

#include <retroforge/core/character_definition.hpp>
#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/movement_capability.hpp>
#include <retroforge/core/reputation_definition.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <variant>
#include <vector>

using namespace retroforge;
using namespace retroforge::core;
using namespace retroforge::engine;
using namespace std::chrono_literals;

namespace {

AssetId new_id() { return AssetId::generate().value(); }

AssetMetadata metadata(AssetKind kind)
{
    AssetMetadata info;
    info.id = new_id();
    info.kind = kind;
    info.display_name = "Test";
    info.description = "A test asset.";
    return info;
}

Operand var(const std::string& name, ValueType type)
{
    return {type, ValueSource::variable, false, name};
}

Operand doc(ValueType type, const std::string& json)
{
    return {type, ValueSource::literal, Document{json}, {}};
}

Operand number(std::int64_t value) { return literal(value); }
Operand text(const std::string& value) { return literal(value); }

EventAction action(const std::string& id, const std::string& type,
                   std::map<std::string, Operand> parameters)
{
    EventAction result;
    result.id = id;
    result.type = type;
    result.parameters = std::move(parameters);
    return result;
}

EventAction log_action(const std::string& id) { return action(id, "test.log", {{"text", text(id)}}); }

struct Context : IEventContext {
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override
    {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string& key) const override { return key == "on"; }
    std::optional<EventValue> game_variable(const AssetId&, const std::string&) const override
    {
        return std::nullopt;
    }
};

struct World {
    AssetRegistry registry;
    Context context;
    ReputationStore reputation{registry};
    QuestLog quests{registry, context, reputation};
    EventInterpreter events;
    AssetId hero = new_id();
    std::vector<std::string> log;
    std::vector<EventReport> reports;

    explicit World(EventLimits limits = {}) : events(registry, context, reputation, quests, limits)
    {
        reputation.set_sink(&events);
        quests.set_sink(&events);
        ActionSchema schema{{{"text", {ValueType::text}}}, {}};
        REQUIRE(events.register_action("test.log", schema, [this](const ActionCall& call) {
            log.push_back(std::get<std::string>(call.parameters.at("text")));
            return ActionResult::success(std::nullopt);
        }));
        events.set_listener([this](const EventReport& report) { reports.push_back(report); });
    }
    AssetId add(const EventData& data)
    {
        const auto info = metadata(AssetKind::event_definition);
        REQUIRE(registry.register_asset(std::make_shared<const EventDefinition>(info, data)));
        return info.id;
    }
    AssetId add(std::vector<EventAction> actions)
    {
        EventData data;
        data.actions = std::move(actions);
        return add(data);
    }
    AssetId guild()
    {
        const auto info = metadata(AssetKind::reputation_definition);
        REQUIRE(registry.register_asset(std::make_shared<const ReputationDefinition>(
            info, ReputationData{ReputationTargetType::faction, 0, 100, 0,
                                 {{"new", "New", 0, 100}}})));
        return info.id;
    }
    ExecutionId start(const AssetId& id)
    {
        const auto started = events.start({{DefinitionScope::asset, id}, hero, {}});
        REQUIRE(started);
        REQUIRE(started.value());
        return *started.value();
    }
    void update(std::chrono::milliseconds elapsed = 0ms) { REQUIRE(events.update(elapsed)); }
};

} // namespace

TEST_CASE("Events run actions in order with branches, variables and delays", "[events]")
{
    World world;
    EventData data;
    data.variables = {{"count", {number(0)}}};
    auto set = action("set", "variable.set", {{"name", text("count")}, {"value", number(2)}});
    auto yes = log_action("yes");
    Condition more;
    more.type = ConditionType::compare;
    more.comparison = Comparison::greater;
    more.left = var("count", ValueType::integer);
    more.right = number(1);
    yes.condition = more;
    auto no = log_action("no");
    Condition less = more;
    less.comparison = Comparison::less;
    no.condition = less;
    auto later = log_action("later");
    later.delay_ms = 100;
    data.actions = {log_action("first"), set, yes, no, later};
    const auto event = world.add(data);

    world.start(event);
    CHECK(world.log.empty()); // Nothing runs inside start.
    world.update(500ms);
    CHECK(world.log == std::vector<std::string>{"first", "yes"});
    world.update(99ms);
    CHECK(world.log.size() == 2);
    CHECK(world.reports.empty());
    world.update(1ms);
    CHECK(world.log.back() == "later");
    REQUIRE(world.reports.size() == 1);
    CHECK(world.reports[0].status == EventStatus::completed);

    data.condition = Condition{};
    data.condition->type = ConditionType::world;
    data.condition->key = "off";
    world.start(world.add(data));
    world.update();
    CHECK(world.reports.back().status == EventStatus::skipped);
}

TEST_CASE("Reentry policies, chaining and cancellation", "[events]")
{
    World world;
    EventData data;
    auto waits = log_action("b");
    waits.delay_ms = 10;
    data.actions = {log_action("a"), waits};
    const auto queued = world.add(data);
    world.start(queued);
    world.start(queued);
    world.update();
    CHECK(world.log == std::vector<std::string>{"a"});
    world.update(10ms);
    CHECK(world.log == std::vector<std::string>{"a", "b", "a"});
    world.update(10ms);
    CHECK(world.log.size() == 4);

    data.reentry = ReentryPolicy::skip;
    const auto skipped = world.add(data);
    const auto id = world.start(skipped);
    const auto again = world.events.start({{DefinitionScope::asset, skipped}, world.hero, {}});
    REQUIRE(again);
    CHECK_FALSE(again.value());
    world.update();
    CHECK(world.events.cancel(id));
    CHECK_FALSE(world.events.cancel(id));
    CHECK(world.reports.back().status == EventStatus::cancelled);
    world.update(10ms);
    CHECK(world.log.back() == "a");

    world.log.clear();
    const auto child = world.add({log_action("child")});
    world.start(world.add(
        {action("go", "event.start", {{"event", literal(child)}}), log_action("parent")}));
    world.update();
    CHECK(world.log == std::vector<std::string>{"parent", "child"});
}

TEST_CASE("A failed action ends the event and leaves state valid", "[events]")
{
    World world;
    const auto guild = world.guild();
    const auto change =
        action("rep", "reputation.change", {{"target", literal(guild)}, {"amount", number(5)}});
    world.start(world.add(
        {change, action("bad", "quest.complete", {{"instance", literal(new_id())}}),
         log_action("never")}));
    world.update();
    REQUIRE(world.reports.size() == 1);
    CHECK(world.reports[0].status == EventStatus::failed);
    CHECK(world.reports[0].action == "bad");
    CHECK(world.reports[0].error->code == "quest.unknown");
    CHECK(world.log.empty());
    CHECK(world.reputation.value(world.hero, guild).value() == 5);

    world.start(world.add({action("say", "message.show", {{"text", text("hi")}})}));
    world.update();
    CHECK(world.reports.back().error->code == "event.no_handler");
    CHECK_FALSE(world.events.set_handler("reputation.change", [](const ActionCall&) {
        return ActionResult::success(std::nullopt);
    }));
}

TEST_CASE("Events drive quests without repeating rewards", "[events]")
{
    World world;
    int granted = 0;
    world.quests.set_reward_handler("test", [&](const auto&, const auto&) {
        ++granted;
        return Result<void>::success();
    });
    EventData data;
    data.variables = {{"q", {literal(new_id())}}};
    const std::string quest =
        R"({"steps":[{"id":"talk","objectives":[{"id":"hi","type":"dialogue","key":"hi"}]}],)"
        R"("rewards":[{"id":"r","type":"test","amount":1}]})";
    auto create = action("create", "quest.create", {{"quest", doc(ValueType::quest, quest)}});
    create.store = "q";
    const auto q = var("q", ValueType::id);
    data.actions = {
        create,
        action("objective", "quest.add_objective",
               {{"instance", q}, {"step", text("talk")},
                {"objective", doc(ValueType::quest_objective,
                                  R"({"id":"bye","type":"dialogue","key":"bye"})")}}),
        action("step", "quest.add_step",
               {{"instance", q},
                {"step", doc(ValueType::quest_step,
                             R"({"id":"go","objectives":[{"id":"x","type":"location","key":"x"}]})")}}),
        action("activate", "quest.activate", {{"instance", q}}),
        action("hi", "quest.progress", {{"instance", q}, {"objective", text("hi")}}),
        action("done", "quest.complete", {{"instance", q}}),
        action("claim", "quest.claim_rewards", {{"instance", q}}),
        action("again", "quest.complete", {{"instance", q}})};
    world.start(world.add(data));
    world.update();
    REQUIRE(world.reports.size() == 1);
    CHECK(world.reports[0].action == "again");
    CHECK(granted == 1);
    const auto ids = world.quests.quests(world.hero);
    REQUIRE(ids.size() == 1);
    CHECK(world.quests.find(ids[0])->status == QuestStatus::completed);
    CHECK(world.quests.data(ids[0]).value().steps.size() == 2);
}

TEST_CASE("Notification cycles stop at the depth and queue limits", "[events]")
{
    World world{{8, 64, 3, 1024}};
    const auto guild = world.guild();
    const auto event = world.add(
        {action("rep", "reputation.change", {{"target", literal(guild)}, {"amount", number(1)}})});
    int routed = 0;
    world.events.set_router([&](const DomainNotification& notification) {
        std::vector<EventRequest> requests;
        if (std::holds_alternative<ReputationValueChanged>(notification)) {
            ++routed;
            requests.push_back({{DefinitionScope::asset, event}, world.hero, {}});
        }
        return requests;
    });
    REQUIRE(world.reputation.increase(world.hero, guild, 1));
    CHECK(world.reputation.value(world.hero, guild).value() == 1); // Not run yet.
    world.update();
    // The external change, then executions at depths 0 to 3.
    CHECK(world.reputation.value(world.hero, guild).value() == 5);
    CHECK(routed == 5);
    CHECK(world.reports.back().error->code == "event.depth_limit");
    CHECK(world.events.execution_count() == 0);

    for (int i = 0; i < 8; ++i) world.start(event);
    CHECK_FALSE(world.events.start({{DefinitionScope::asset, event}, world.hero, {}}));
    world.events.cancel_all();
    CHECK(world.events.execution_count() == 0);
}

TEST_CASE("The action limit defers work and self-chaining is bounded", "[events]")
{
    World world{{8, 8, 2, 1}};
    world.start(world.add({log_action("a"), log_action("b")}));
    world.update();
    CHECK(world.log.size() == 1);
    world.update();
    CHECK(world.log.size() == 2);

    // An event that starts whatever event its payload names: itself.
    Operand self{ValueType::id, ValueSource::payload, false, "event_id"};
    const auto loop = world.add({action("again", "event.start", {{"event", self}})});
    REQUIRE(world.events.start({{DefinitionScope::asset, loop}, world.hero, {{"event_id", loop}}}));
    world.reports.clear();
    for (int i = 0; i < 6; ++i) world.update();
    REQUIRE(world.reports.size() == 3);
    CHECK(world.reports.back().error->code == "event.depth_limit");
    CHECK(world.events.execution_count() == 0);
}

TEST_CASE("Events create, toggle and remove runtime definitions", "[events]")
{
    World world;
    EventData inner;
    inner.actions = {log_action("inner")};
    const auto inner_json = serialize_event_data(inner);
    REQUIRE(inner_json);
    TriggerData trigger;
    trigger.category = TriggerCategory::game_started;
    trigger.event = {DefinitionScope::runtime, new_id()}; // Replaced by "event".
    const auto trigger_json = serialize_trigger_data(trigger);
    REQUIRE(trigger_json);

    EventData data;
    data.variables = {{"e", {literal(new_id())}}, {"t", {literal(new_id())}}};
    auto make_event = action("event", "event.create",
                             {{"event", doc(ValueType::event, inner_json.value())}});
    make_event.store = "e";
    auto make_trigger = action("trigger", "trigger.create",
                               {{"trigger", doc(ValueType::trigger, trigger_json.value())},
                                {"event", var("e", ValueType::id)}});
    make_trigger.store = "t";
    data.actions = {
        make_event, make_trigger,
        action("off", "trigger.disable", {{"trigger", var("t", ValueType::id)}}),
        action("run", "event.start",
               {{"event", var("e", ValueType::id)}, {"runtime", literal(true)}})};
    world.start(world.add(data));
    world.update();
    CHECK(world.reports.front().status == EventStatus::completed);
    CHECK(world.log == std::vector<std::string>{"inner"});
    const auto created = world.events.runtime_definitions();
    REQUIRE(created.events.size() == 1);
    REQUIRE(created.triggers.size() == 1);
    CHECK_FALSE(created.triggers[0].data.enabled);
    CHECK(created.triggers[0].owner.id == world.hero);

    // The event cannot be removed while a trigger names it.
    const auto event_id = literal(created.events[0].id);
    const auto remove = action("e", "event.remove", {{"event", event_id}});
    world.start(world.add({remove}));
    world.update();
    CHECK(world.reports.back().status == EventStatus::failed);
    CHECK(world.events.runtime_definitions() == created);
    world.start(world.add(
        {action("t", "trigger.remove", {{"trigger", literal(created.triggers[0].id)}}), remove}));
    world.update();
    CHECK(world.events.runtime_definitions() == RuntimeDefinitions{});

    REQUIRE(world.events.load_runtime_definitions(created));
    CHECK(world.events.runtime_definitions() == created);
}

TEST_CASE("A duplicate notification cannot repeat quest rewards", "[events]")
{
    World world;
    int granted = 0;
    world.quests.set_reward_handler("test", [&](const auto&, const auto&) {
        ++granted;
        return Result<void>::success();
    });
    QuestStep step;
    step.id = "talk";
    step.objectives.resize(1);
    step.objectives[0].id = "a";
    step.objectives[0].key = "a";
    QuestData quest;
    quest.steps = {step};
    quest.rewards = {{"r", "test", {}, {}, 1}};
    const auto id = world.quests.create_runtime(world.hero, quest);
    REQUIRE(id);
    REQUIRE(world.quests.activate(id.value()));
    const auto finish = world.add(
        {action("done", "quest.complete", {{"instance", literal(id.value())}})});
    world.events.set_router([&](const DomainNotification& notification) {
        std::vector<EventRequest> requests;
        if (std::holds_alternative<ReputationValueChanged>(notification)) {
            requests.push_back({{DefinitionScope::asset, finish}, world.hero, {}});
        }
        return requests;
    });
    world.events.publish(ReputationValueChanged{});
    world.events.publish(ReputationValueChanged{});
    world.update();
    REQUIRE(world.reports.size() == 2);
    CHECK(world.reports[0].status == EventStatus::completed);
    CHECK(world.reports[1].error->code == "quest.transition");
    CHECK(granted == 1);
}

TEST_CASE("Conditions read quest and reputation state", "[events]")
{
    World world;
    const auto guild = world.guild();
    QuestStep step;
    step.id = "talk";
    step.objectives.resize(2);
    step.objectives[0].id = "a";
    step.objectives[0].key = "a";
    step.objectives[1].id = "b";
    step.objectives[1].key = "b";
    QuestData quest;
    quest.steps = {step};
    const auto id = world.quests.create_runtime(world.hero, quest);
    REQUIRE(id);
    REQUIRE(world.quests.activate(id.value()));

    const auto when = [&](const std::string& name, Condition condition) {
        auto result = log_action(name);
        result.condition = std::move(condition);
        return result;
    };
    Condition state;
    state.type = ConditionType::quest_state;
    state.target = literal(id.value());
    state.instance = true;
    state.status = QuestStatus::active;
    Condition first = state;
    first.type = ConditionType::objective_state;
    first.key = "a";
    first.progress = ProgressState::active;
    Condition second = first;
    second.key = "b"; // Not active yet in a sequential step.
    Condition finished = state;
    finished.type = ConditionType::step_state;
    finished.key = "talk";
    Condition liked;
    liked.type = ConditionType::reputation;
    liked.target = literal(guild);
    liked.minimum = 1;
    Condition unliked;
    unliked.type = ConditionType::none_of;
    unliked.children = {liked};

    world.start(world.add({when("state", state), when("first", first), when("second", second),
                           when("finished", finished), when("liked", liked),
                           when("unliked", unliked)}));
    world.update();
    CHECK(world.log == std::vector<std::string>{"state", "first", "unliked"});
}

TEST_CASE("Character actions change the actor's character", "[events]")
{
    World world;
    const auto layout = metadata(AssetKind::equipment_layout);
    REQUIRE(world.registry.register_asset(std::make_shared<const EquipmentLayout>(
        layout, EquipmentLayoutData{{"hand"}, {"weapon"}})));
    auto definition = metadata(AssetKind::character_definition);
    definition.dependencies = {{layout.id, "layout"}};
    CharacterData data;
    data.statistics = {{"str", 5}};
    REQUIRE(world.registry.register_asset(
        std::make_shared<const CharacterDefinition>(definition, data)));
    const auto item = metadata(AssetKind::item_definition);
    REQUIRE(world.registry.register_asset(
        std::make_shared<const ItemDefinition>(item, ItemData{})));
    auto made = Character::create(world.registry, definition.id);
    REQUIRE(made);
    Character& character = *made.value();
    set_character_action_handlers(world.events,
                                  [&](const AssetId&) -> Character* { return &character; });

    world.start(world.add(
        {action("give", "item.give", {{"item", literal(item.id)}, {"quantity", number(3)}}),
         action("take", "item.remove", {{"item", literal(item.id)}, {"quantity", number(1)}}),
         action("str", "statistic.change", {{"statistic", text("str")}, {"amount", number(2)}}),
         action("swim", "movement.set",
                {{"capability", text("swim")}, {"enabled", literal(true)}}),
         action("limit", "inventory.set_limits", {{"max_stacks", number(2)}}),
         action("bad", "item.give", {{"item", literal(item.id)}, {"quantity", number(-1)}})}));
    world.update();
    CHECK(world.reports.back().action == "bad");
    CHECK(character.inventory().count(item.id) == 2);
    CHECK(character.base_statistics().at("str") == 7);
    CHECK((character.movement_capabilities() & movement_capability::swim) != 0);
    CHECK(character.inventory().limits().max_stacks == 2);
}

TEST_CASE("Character actions use the character's public operations", "[events]")
{
    World world;
    set_character_action_handlers(world.events,
                                  [](const AssetId&) -> Character* { return nullptr; });
    world.start(world.add(
        {action("s", "statistic.change", {{"statistic", text("str")}, {"amount", number(1)}})}));
    world.update();
    CHECK(world.reports.back().error->code == "event.no_character");
}
