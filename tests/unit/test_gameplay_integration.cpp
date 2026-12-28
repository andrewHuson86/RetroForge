// Phase 14.6: reputation, quests, events and triggers working together.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/trigger_system.hpp>

using namespace retroforge;
using core::AssetId;
using core::TriggerCategory;
using C = TriggerCategory;
using S = core::QuestStatus;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId guild = make_id(1);
const AssetId herb = make_id(2);
const AssetId hero = make_id(200);

class Context final : public engine::IEventContext {
public:
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return herbs; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return false; }
    std::optional<core::EventValue> game_variable(const AssetId&,
                                                  const std::string&) const override {
        return std::nullopt;
    }
    std::uint64_t herbs{};
};

core::AssetMetadata metadata(AssetId id, core::AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

core::EventAction act(const std::string& id, const std::string& type,
                      std::map<std::string, core::Operand> parameters,
                      const std::string& store = {}) {
    core::EventAction action;
    action.id = id;
    action.type = type;
    action.parameters = std::move(parameters);
    action.store = store;
    return action;
}

core::Operand text(const char* value) { return core::literal(std::string(value)); }
core::Operand number(std::int64_t value) { return core::literal(value); }
core::Operand document(core::ValueType type, std::string json) {
    return {type, core::ValueSource::literal, core::Document{std::move(json)}, {}};
}
core::Operand variable(const char* name) {
    return {core::ValueType::id, core::ValueSource::variable, AssetId{}, name};
}

core::QuestObjective talk(const std::string& id, const std::string& key) {
    core::QuestObjective objective;
    objective.id = id;
    objective.type = core::QuestObjectiveType::interaction;
    objective.key = key;
    return objective;
}

core::QuestData quest(std::vector<core::QuestStep> steps) {
    core::QuestData data;
    data.steps = std::move(steps);
    return data;
}

core::QuestStep step(const std::string& id, std::vector<core::QuestObjective> objectives) {
    core::QuestStep result;
    result.id = id;
    result.objectives = std::move(objectives);
    return result;
}

// Shared immutable assets, so that a restored game sees the same project.
struct Project {
    core::AssetRegistry registry;

    Project() {
        core::ReputationData levels;
        levels.maximum = 100;
        levels.levels = {{"stranger", "Stranger", 0, 9}, {"friend", "Friend", 10, 100}};
        add(std::make_shared<core::ReputationDefinition>(
            metadata(guild, core::AssetKind::reputation_definition), levels));
        core::ItemData item;
        add(std::make_shared<core::ItemDefinition>(
            metadata(herb, core::AssetKind::item_definition), item));
    }

    void add(std::shared_ptr<core::AssetDefinition> asset) {
        REQUIRE(registry.register_asset(std::move(asset)));
    }

    void quest_asset(std::uint8_t id, core::QuestData data) {
        add(std::make_shared<core::QuestDefinition>(
            metadata(make_id(id), core::AssetKind::quest_definition), std::move(data)));
    }

    core::EventRef event(std::uint8_t id, std::vector<core::EventAction> actions,
                         std::map<std::string, core::EventVariable> variables = {}) {
        core::EventData data;
        data.actions = std::move(actions);
        data.variables = std::move(variables);
        data.reentry = core::ReentryPolicy::parallel;
        add(std::make_shared<core::EventDefinition>(
            metadata(make_id(id), core::AssetKind::event_definition), std::move(data)));
        return {core::DefinitionScope::asset, make_id(id)};
    }

    void trigger(std::uint8_t id, C category, core::EventRef event_ref,
                 core::TriggerPolicy policy = core::TriggerPolicy::repeatable,
                 std::map<std::string, core::Operand> match = {}) {
        core::TriggerData data;
        data.category = category;
        data.event = event_ref;
        data.policy = policy;
        data.match = std::move(match);
        add(std::make_shared<core::TriggerDefinition>(
            metadata(make_id(id), core::AssetKind::trigger_definition), data));
    }
};

// One playthrough, wired the way a game wires it.
struct Game {
    Context context;
    engine::ReputationStore reputation;
    engine::QuestLog quests;
    engine::EventInterpreter events;
    engine::TriggerSystem triggers;
    std::vector<std::string> marks;
    std::vector<engine::EventReport> failures;

    explicit Game(Project& project)
        : reputation(project.registry), quests(project.registry, context, reputation),
          events(project.registry, context, reputation, quests),
          triggers(project.registry, events) {
        quests.set_sink(&events);
        reputation.set_sink(&events);
        engine::set_standard_reward_handlers(
            quests, [](const AssetId&) { return engine::QuestRewardTarget{}; }, reputation);
        core::ActionSchema schema;
        schema.parameters.emplace("mark", core::ActionParameter{core::ValueType::text});
        REQUIRE(events.register_action("test.mark", schema, [this](const auto& call) {
            marks.push_back(std::get<std::string>(call.parameters.at("mark")));
            return engine::ActionResult::success(std::nullopt);
        }));
        events.set_listener([this](const engine::EventReport& report) {
            if (report.status == engine::EventStatus::failed) failures.push_back(report);
        });
        triggers.set_error_listener(
            [](const AssetId&, const core::Error& error) { FAIL(error.message); });
    }

    void run(std::chrono::milliseconds elapsed = {}) { REQUIRE(events.update(elapsed)); }

    void send(C category, engine::EventPayload fields = {}) {
        events.publish(engine::GameplayNotification{category, hero, std::move(fields)});
        run();
    }

    const engine::QuestInstance& only(std::uint8_t definition) const {
        const engine::QuestInstance* found = nullptr;
        for (const auto& id : quests.quests(hero)) {
            const auto* instance = quests.find(id);
            if (instance->definition_id ==
                (definition ? make_id(definition) : AssetId{})) {
                REQUIRE_FALSE(found);
                found = instance;
            }
        }
        REQUIRE(found);
        return *found;
    }

    std::int64_t standing() const { return reputation.value(hero, guild).value(); }
};

core::EventAction mark(const char* value) {
    return act(std::string("mark_") + value, "test.mark", {{"mark", text(value)}});
}

core::EventAction change(std::int64_t amount) {
    return act("change", "reputation.change",
               {{"target", core::literal(guild)}, {"amount", number(amount)}});
}

using Marks = std::vector<std::string>;

} // namespace

TEST_CASE("Events, thresholds, triggers and quest rewards form one chain", "[integration]") {
    Project project;
    // Quest 10: finished by an interaction; its reward raises reputation.
    auto first = quest({step("greet", {talk("hello", "elder")})});
    first.requirements.push_back(core::QuestRequirement{});
    first.requirements.back().type = core::QuestRequirementType::reputation;
    first.requirements.back().target = guild;
    first.requirements.back().level = "friend";
    core::QuestReward reward;
    reward.id = "standing";
    reward.type = "reputation";
    reward.target = guild;
    reward.amount = 30;
    first.rewards.push_back(reward);
    project.quest_asset(10, first);
    // Quest 11: needs more reputation than the event alone gives.
    auto second = quest({step("s", {talk("o", "x")})});
    second.requirements = first.requirements;
    second.requirements.back().level.reset();
    second.requirements.back().minimum = 40;
    project.quest_asset(11, second);

    const auto befriend = project.event(20, {change(10)});
    const auto offer = project.event(
        21,
        {act("offer", "quest.offer", {{"quest", core::literal(make_id(10))}}, "instance"),
         act("activate", "quest.activate", {{"instance", variable("instance")}}),
         mark("offered")},
        {{"instance", {core::literal(make_id(250))}}});
    const auto report = project.event(
        22, {act("report", "quest.report",
                 {{"type", text("interaction")}, {"key", text("elder")}})});
    const auto stepped = project.event(23, {mark("step")});
    const auto unlock = project.event(
        24, {act("offer", "quest.offer", {{"quest", core::literal(make_id(11))}}),
             mark("unlocked")});
    project.trigger(100, C::game_started, befriend);
    project.trigger(101, C::reputation_threshold_crossed, offer, core::TriggerPolicy::once,
                    {{"threshold", number(10)}});
    project.trigger(102, C::object_interacted, report);
    project.trigger(103, C::quest_step_completed, stepped);
    project.trigger(104, C::quest_completed, unlock, core::TriggerPolicy::once);

    Game game{project};
    CHECK_FALSE(game.quests.is_available(hero, make_id(10)).value());
    game.send(C::game_started);
    CHECK(game.only(10).status == S::active);
    CHECK_FALSE(game.quests.is_available(hero, make_id(11)).value());

    game.send(C::object_interacted, {{"key", std::string("elder")}});
    CHECK(game.only(10).status == S::completed);
    CHECK(game.standing() == 40);
    CHECK(game.only(11).status == S::available);
    CHECK(game.marks == Marks{"offered", "step", "unlocked"});

    // Delivering the same notification again changes nothing.
    game.send(C::object_interacted, {{"key", std::string("elder")}});
    CHECK(game.standing() == 40);
    CHECK(game.marks.size() == 3);
    CHECK(game.failures.empty());
}

TEST_CASE("Events re-check item and reputation objectives", "[integration]") {
    Project project;
    auto herbs = talk("herbs", {});
    herbs.type = core::QuestObjectiveType::item_collection;
    herbs.target = herb;
    auto standing = talk("standing", {});
    standing.type = core::QuestObjectiveType::reputation;
    standing.target = guild;
    standing.minimum = 10;
    project.quest_asset(10, quest({step("s", {herbs, standing})}));
    project.event(20, {change(10)});

    Game game{project};
    REQUIRE(game.events.set_handler("item.give", [&game](const auto&) {
        ++game.context.herbs;
        return engine::ActionResult::success(std::nullopt);
    }));
    const auto id = game.quests.offer(hero, make_id(10));
    REQUIRE(id);
    REQUIRE(game.quests.activate(id.value()));
    project.event(21, {act("give", "item.give",
                           {{"item", core::literal(herb)}, {"quantity", number(1)}})});
    REQUIRE(game.events.start({{core::DefinitionScope::asset, make_id(21)}, hero, {}}));
    REQUIRE(game.events.start({{core::DefinitionScope::asset, make_id(20)}, hero, {}}));
    game.run();
    CHECK(game.only(10).status == S::completed);
}

TEST_CASE("Location reports count a delivery once", "[integration]") {
    Project project;
    auto visit = talk("visit", "shrine");
    visit.type = core::QuestObjectiveType::location;
    visit.count = 2;
    project.quest_asset(10, quest({step("s", {visit})}));
    const auto report = project.event(
        20, {act("report", "quest.report",
                 {{"type", text("location")}, {"key", text("shrine")},
                  {"delivery", core::literal(make_id(50))}})});
    project.trigger(100, C::location_reached, report);

    Game game{project};
    const auto id = game.quests.offer(hero, make_id(10));
    REQUIRE(id);
    REQUIRE(game.quests.activate(id.value()));
    game.send(C::location_reached);
    game.send(C::location_reached);
    CHECK(game.only(10).progress.at("visit") == 1);
    CHECK(game.failures.empty());
}

TEST_CASE("Runtime quests, steps and triggers survive save and restore", "[integration]") {
    Project project;
    const auto finale = project.event(20, {mark("runtime_step"), change(5)});
    core::TriggerData on_step;
    on_step.category = C::quest_step_completed;
    on_step.event = finale;
    on_step.policy = core::TriggerPolicy::once;
    on_step.match.emplace("step_id", text("added"));
    const auto quest_json = core::serialize_quest_data(quest({step("one", {talk("a", "a")})}));
    const auto step_json = core::serialize_quest_data(quest({step("added", {talk("b", "b")})}));
    const auto objective_json =
        core::serialize_quest_data(quest({step("added", {talk("c", "c")})}));
    REQUIRE(quest_json);
    REQUIRE(step_json);
    REQUIRE(objective_json);
    // The action takes one element, so cut it out of the serialized quest.
    const auto element = [](const std::string& json, const char* list) {
        const auto open = json.find('[', json.find(std::string("\"") + list + "\""));
        int depth = 0;
        auto i = open;
        for (; i < json.size(); ++i) {
            if (json[i] == '[') ++depth;
            if (json[i] == ']' && --depth == 0) break;
        }
        return json.substr(open + 1, i - open - 1);
    };
    const auto trigger_json = core::serialize_trigger_data(on_step);
    REQUIRE(trigger_json);
    const auto build = project.event(
        21,
        {act("create", "quest.create",
             {{"quest", document(core::ValueType::quest, quest_json.value())}}, "q"),
         act("activate", "quest.activate", {{"instance", variable("q")}}),
         act("step", "quest.add_step",
             {{"instance", variable("q")},
              {"step", document(core::ValueType::quest_step,
                                element(step_json.value(), "steps"))}}),
         act("objective", "quest.add_objective",
             {{"instance", variable("q")}, {"step", text("added")},
              {"objective", document(core::ValueType::quest_objective,
                                     element(objective_json.value(), "objectives"))}}),
         act("trigger", "trigger.create",
             {{"trigger", document(core::ValueType::trigger, trigger_json.value())},
              {"owner", variable("q")}, {"step", text("added")}})},
        {{"q", {core::literal(make_id(250))}}});

    Game game{project};
    REQUIRE(game.events.start({build, hero, {}}));
    game.run();
    REQUIRE(game.failures.empty());
    REQUIRE(game.quests.report(hero, {core::QuestObjectiveType::interaction, {}, "a", 1, {}}));
    REQUIRE(game.quests.report(hero, {core::QuestObjectiveType::interaction, {}, "b", 1, {}}));
    game.run();

    const auto saved_reputation = game.reputation.serialize();
    const auto saved_quests = game.quests.serialize();
    const auto saved_triggers = game.triggers.serialize();
    REQUIRE(saved_reputation);
    REQUIRE(saved_quests);
    REQUIRE(saved_triggers);

    Game restored{project};
    REQUIRE(restored.reputation.load(saved_reputation.value()));
    REQUIRE(restored.quests.load(saved_quests.value()));
    REQUIRE(restored.triggers.load(saved_triggers.value()));
    restored.run();
    CHECK(restored.marks.empty()); // Loading notifies nobody.
    CHECK(restored.only(0).current_step == "added");
    CHECK(restored.events.runtime_definitions().triggers.size() == 1);

    REQUIRE(restored.quests.report(hero, {core::QuestObjectiveType::interaction, {}, "c", 1, {}}));
    restored.run();
    CHECK(restored.only(0).status == S::completed);
    CHECK(restored.marks == Marks{"runtime_step"});
    CHECK(restored.standing() == 5);
    CHECK(restored.events.runtime_definitions().triggers.empty());
    CHECK(restored.failures.empty());
}

TEST_CASE("Delayed executions are dropped by save and restore", "[integration]") {
    Project project;
    auto late = mark("late");
    late.delay_ms = 100;
    const auto delayed = project.event(20, {mark("early"), late});
    project.trigger(100, C::game_started, delayed, core::TriggerPolicy::once);

    Game game{project};
    CHECK(game.events.idle());
    game.events.publish(engine::GameplayNotification{C::game_started, hero, {}});
    CHECK_FALSE(game.events.idle()); // A notification is waiting.
    game.run();
    CHECK_FALSE(game.events.idle()); // A delayed execution is waiting.
    const auto saved = game.triggers.serialize();
    REQUIRE(saved);
    Game restored{project};
    REQUIRE(restored.triggers.load(saved.value()));
    restored.send(C::game_started); // The one-shot trigger stays spent.
    restored.run(std::chrono::milliseconds{200});
    CHECK(restored.marks.empty());

    game.run(std::chrono::milliseconds{200});
    CHECK(game.marks == Marks{"early", "late"});
    CHECK(game.events.idle());
}

TEST_CASE("Reputation event cycles stop at the depth limit", "[integration]") {
    Project project;
    const auto again = project.event(20, {change(1)});
    project.trigger(100, C::reputation_value_changed, again);

    Game game{project};
    REQUIRE(game.reputation.increase(hero, guild, 1));
    game.run();
    // One from the game, then one per chain depth from 0 to 16.
    CHECK(game.standing() == 1 + 17);
    REQUIRE(game.failures.size() == 1);
    CHECK(game.failures[0].error->code == "event.depth_limit");
    CHECK(game.events.execution_count() == 0);
}

TEST_CASE("A failed action keeps earlier changes and later events run", "[integration]") {
    Project project;
    const auto failing = project.event(
        20, {change(10),
             act("bad", "quest.report", {{"type", text("reputation")}}), mark("unreached")});
    const auto next = project.event(21, {mark("next")});
    project.trigger(100, C::game_started, failing);
    project.trigger(101, C::game_started, next);
    project.trigger(102, C::reputation_level_changed, project.event(22, {mark("level")}));

    Game game{project};
    game.send(C::game_started);
    CHECK(game.standing() == 10);
    CHECK(game.marks == Marks{"next", "level"});
    REQUIRE(game.failures.size() == 1);
    CHECK(game.failures[0].action == "bad");
}
