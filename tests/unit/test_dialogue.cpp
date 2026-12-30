#include <retroforge/engine/dialogue.hpp>

#include <retroforge/engine/quest.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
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

Condition flag(const std::string& key)
{
    Condition result;
    result.type = ConditionType::world;
    result.key = key;
    return result;
}

struct Context : IEventContext {
    std::map<std::string, bool> flags;
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override
    {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string& key) const override
    {
        return flags.contains(key) && flags.at(key);
    }
    std::optional<EventValue> game_variable(const AssetId&, const std::string& name) const override
    {
        if (name == "visits") return EventValue{std::int64_t{2}};
        return std::nullopt;
    }
};

struct World {
    AssetRegistry registry;
    Context context;
    ReputationStore reputation{registry};
    QuestLog quests{registry, context, reputation};
    EventInterpreter events{registry, context, reputation, quests};
    DialogueRunner dialogue{registry, events};
    AssetId hero = new_id();
    std::vector<std::string> log;

    World()
    {
        ActionSchema schema{{{"text", {ValueType::text}}}, {}};
        REQUIRE(events.register_action("test.log", schema, [this](const ActionCall& call) {
            log.push_back(std::get<std::string>(call.parameters.at("text")));
            context.flags[log.back()] = true;
            return ActionResult::success(std::nullopt);
        }));
        REQUIRE(dialogue.bind_event_action());
    }
    AssetId add_event(const std::string& type, const std::string& parameter,
                      const std::string& value)
    {
        EventData data;
        data.actions.push_back({"a", type, {{parameter, literal(value)}}, {}, 0, {}});
        const auto info = metadata(AssetKind::event_definition);
        REQUIRE(registry.register_asset(std::make_shared<const EventDefinition>(info, data)));
        return info.id;
    }
    AssetId add_log(const std::string& value) { return add_event("test.log", "text", value); }
    std::shared_ptr<const DialogueDefinition> add(DialogueData data)
    {
        auto made = std::make_shared<const DialogueDefinition>(
            metadata(AssetKind::dialogue_definition), std::move(data));
        REQUIRE(made->validate());
        REQUIRE(registry.register_asset(made));
        return made;
    }
    void run() { REQUIRE(events.update(0ms)); }
};

DialogueData linear(const std::string& key = "hello")
{
    DialogueData data;
    data.key = key;
    data.speakers["smith"] = {"Smith", std::nullopt};
    data.start = "one";
    DialogueNode one;
    one.id = "one";
    one.speaker = "smith";
    one.text = "Hello.";
    one.next = "two";
    DialogueNode two;
    two.id = "two";
    two.text = "Bye.";
    data.nodes = {one, two};
    return data;
}

} // namespace

TEST_CASE("A linear dialogue advances and reports completion", "[dialogue]")
{
    World world;
    world.add(linear());
    const auto npc = new_id();
    std::vector<GameplayNotification> completed;
    world.events.set_router([&](const DomainNotification& notification) {
        if (const auto* other = std::get_if<GameplayNotification>(&notification)) {
            if (other->category == TriggerCategory::dialogue_completed) {
                completed.push_back(*other);
            }
        }
        return std::vector<EventRequest>{};
    });

    REQUIRE(world.dialogue.start("hello", world.hero, npc));
    CHECK(world.dialogue.speaker()->name == "Smith");
    CHECK(world.dialogue.visible_text() == "Hello.");
    CHECK(world.dialogue.start("hello", world.hero).error().code == "dialogue.busy");
    REQUIRE(world.dialogue.advance());
    CHECK(world.dialogue.speaker() == nullptr);
    REQUIRE(world.dialogue.advance());
    CHECK_FALSE(world.dialogue.active());
    CHECK_FALSE(world.dialogue.advance());
    world.run();
    REQUIRE(completed.size() == 1);
    CHECK(completed[0].actor_id == world.hero);
    CHECK(std::get<std::string>(completed[0].fields.at("key")) == "hello");
    CHECK(std::get<AssetId>(completed[0].fields.at("source_id")) == npc);
}

TEST_CASE("Text is revealed over time by whole characters", "[dialogue]")
{
    World world;
    auto data = linear();
    data.characters_per_second = 10;
    data.nodes[0].text = "a\xC3\xA9z";
    world.add(data);
    REQUIRE(world.dialogue.start("hello", world.hero));
    CHECK(world.dialogue.visible_text().empty());
    REQUIRE(world.dialogue.update(200ms));
    CHECK(world.dialogue.visible_text() == "a\xC3\xA9");
    CHECK_FALSE(world.dialogue.revealed());
    CHECK_FALSE(world.dialogue.update(-1ms));
    REQUIRE(world.dialogue.advance()); // Skips the reveal, stays on the node.
    CHECK(world.dialogue.revealed());
    CHECK(world.dialogue.node()->id == "one");
    REQUIRE(world.dialogue.advance());
    CHECK(world.dialogue.visible_text().empty());
    REQUIRE(world.dialogue.update(std::chrono::milliseconds::max()));
    CHECK(world.dialogue.revealed());
}

TEST_CASE("Choices and branches follow conditions and start events", "[dialogue]")
{
    World world;
    auto data = linear();
    auto& one = data.nodes[0];
    one.event = world.add_log("entered");
    Condition visited;
    visited.type = ConditionType::compare;
    visited.comparison = Comparison::greater;
    visited.left = Operand{ValueType::integer, ValueSource::game, false, "visits"};
    visited.right = literal(std::int64_t{1});
    one.choices = {{"ask", "Ask", std::nullopt, "two", world.add_log("asked")},
                   {"friend", "Friend", visited, "", std::nullopt},
                   {"secret", "Secret", flag("trusted"), "two", std::nullopt}};
    DialogueNode three;
    three.id = "three";
    three.text = "You asked.";
    data.nodes[1].branches = {{flag("asked"), "three"}};
    data.nodes.push_back(three);
    world.add(data);

    REQUIRE(world.dialogue.start("hello", world.hero));
    world.run();
    auto offered = world.dialogue.choices();
    REQUIRE(offered);
    REQUIRE(offered.value().size() == 2);
    CHECK(offered.value()[1]->id == "friend");
    CHECK(world.dialogue.advance().error().code == "dialogue.choice_needed");
    CHECK(world.dialogue.choose("secret").error().code == "dialogue.no_choice");
    world.context.flags["trusted"] = true;
    CHECK(world.dialogue.choices().value().size() == 3);
    REQUIRE(world.dialogue.choose("ask"));
    world.run();
    CHECK(world.log == std::vector<std::string>{"entered", "asked"});
    REQUIRE(world.dialogue.advance()); // The choice's event made the branch true.
    CHECK(world.dialogue.node()->id == "three");
    world.dialogue.cancel();
    CHECK_FALSE(world.dialogue.active());
    CHECK(world.dialogue.choices().value().empty());
}

TEST_CASE("Events start dialogues and an NPC trigger reaches them", "[dialogue]")
{
    World world;
    world.add(linear());
    world.add(linear("after"));
    const auto talk = world.add_event("dialogue.start", "key", "hello");
    const auto follow = world.add_event("dialogue.start", "key", "after");
    world.events.set_router([&](const DomainNotification& notification) {
        std::vector<EventRequest> requests;
        const auto& other = std::get<GameplayNotification>(notification);
        if (other.category == TriggerCategory::object_interacted) {
            requests.push_back({{DefinitionScope::asset, talk}, other.actor_id, {}});
        } else if (other.category == TriggerCategory::dialogue_completed &&
                   std::get<std::string>(other.fields.at("key")) == "hello") {
            requests.push_back({{DefinitionScope::asset, follow}, other.actor_id, {}});
        }
        return requests;
    });

    world.events.publish(GameplayNotification{TriggerCategory::object_interacted, world.hero, {}});
    world.run();
    REQUIRE(world.dialogue.active());
    REQUIRE(world.dialogue.advance());
    REQUIRE(world.dialogue.advance());
    world.run();
    REQUIRE(world.dialogue.active());
    CHECK(world.dialogue.node()->text == "Hello.");
}

TEST_CASE("Dialogue definitions round trip and reject bad data", "[dialogue]")
{
    World world;
    auto data = linear();
    data.characters_per_second = 30;
    data.nodes[0].choices = {{"a", "A", flag("on"), "two", world.add_log("x")}};
    data.nodes[0].branches = {{flag("on"), ""}};
    const auto definition = world.add(data);
    const JsonDialogueDefinitionCodec codec;
    const auto written = codec.serialize(*definition);
    REQUIRE(written);
    const auto read = codec.deserialize(written.value());
    REQUIRE(read);
    CHECK(std::dynamic_pointer_cast<const DialogueDefinition>(read.value())->data() == data);
    auto unknown = written.value();
    unknown.replace(unknown.find("\"start\""), 7, "\"strat\"");
    CHECK_FALSE(codec.deserialize(unknown));

    const auto invalid = [](DialogueData bad) {
        return !DialogueDefinition(metadata(AssetKind::dialogue_definition), bad).validate();
    };
    auto bad = linear();
    bad.nodes[0].next = "missing";
    CHECK(invalid(bad));
    bad = linear();
    bad.nodes[1].id = "one";
    CHECK(invalid(bad));
    bad = linear();
    bad.nodes[0].speaker = "nobody";
    CHECK(invalid(bad));
    bad = linear();
    Condition payload;
    payload.type = ConditionType::compare;
    payload.left = Operand{ValueType::boolean, ValueSource::payload, false, "x"};
    payload.right = literal(true);
    bad.nodes[0].branches = {{payload, ""}};
    CHECK(invalid(bad));
}

TEST_CASE("Dialogue references and keys are checked", "[dialogue]")
{
    World world;
    world.add(linear());
    CHECK(DialogueReferenceValidator{}.validate(world.registry).empty());
    CHECK(world.dialogue.start("nothing", world.hero).error().code == "dialogue.unknown");

    auto broken = linear("broken");
    broken.nodes[0].event = new_id();
    world.add(broken);
    CHECK_FALSE(world.dialogue.start("broken", world.hero));
    CHECK_FALSE(world.dialogue.active());

    world.add(linear()); // A second "hello".
    CHECK(world.dialogue.start("hello", world.hero).error().code == "dialogue.ambiguous");
    CHECK(DialogueReferenceValidator{}.validate(world.registry).size() == 3);
}
