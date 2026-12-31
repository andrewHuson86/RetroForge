#include <retroforge/engine/sequence.hpp>

#include <retroforge/core/animation_definition.hpp>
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

class Plain final : public AssetDefinition {
public:
    explicit Plain(AssetMetadata info) : AssetDefinition(std::move(info)) {}
};

struct Context : IEventContext {
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override
    {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return false; }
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
    EventInterpreter events{registry, context, reputation, quests};
    DialogueRunner dialogue{registry, events};
    Camera camera;
    SequencePlayer player{registry, events, &dialogue, &camera};
    AssetId hero = new_id();
    std::vector<std::string> log;
    std::vector<std::string> completed;

    World()
    {
        camera.set_size({320, 180});
        ActionSchema schema{{{"text", {ValueType::text}}}, {}};
        REQUIRE(events.register_action("test.log", schema, [this](const ActionCall& call) {
            log.push_back(std::get<std::string>(call.parameters.at("text")));
            return ActionResult::success(std::nullopt);
        }));
        REQUIRE(player.bind_event_action());
        events.set_router([this](const DomainNotification& notification) {
            const auto* done = std::get_if<GameplayNotification>(&notification);
            if (done && done->category == TriggerCategory::sequence_completed) {
                completed.push_back(std::get<std::string>(done->fields.at("key")));
            }
            return std::vector<EventRequest>{};
        });
    }
    AssetId asset(AssetKind kind)
    {
        const auto info = metadata(kind);
        REQUIRE(registry.register_asset(std::make_shared<const Plain>(info)));
        return info.id;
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
    std::shared_ptr<const SequenceDefinition> add(SequenceData data)
    {
        auto made = std::make_shared<const SequenceDefinition>(
            metadata(AssetKind::sequence_definition), std::move(data));
        REQUIRE(made->validate());
        REQUIRE(registry.register_asset(made));
        return made;
    }
    void add_talk()
    {
        DialogueData data;
        data.key = "talk";
        data.start = "a";
        data.nodes.push_back({"a", "", "Hello", {}, {}, {}, {}, ""});
        REQUIRE(registry.register_asset(std::make_shared<const DialogueDefinition>(
            metadata(AssetKind::dialogue_definition), data)));
    }
    void run(std::chrono::milliseconds elapsed)
    {
        REQUIRE(player.update(elapsed));
        REQUIRE(events.update(0ms));
    }
};

SequenceElement words(const std::string& text, std::uint32_t speed = 0)
{
    SequenceElement element;
    element.type = SequenceElementType::text;
    element.text = text;
    element.characters_per_second = speed;
    return element;
}

SequenceElement picture(SequenceElementType type, const AssetId& id)
{
    SequenceElement element;
    element.type = type;
    element.asset = id;
    return element;
}

SequenceScene scene(const std::string& id, std::uint32_t duration = 0,
                    std::vector<SequenceElement> elements = {})
{
    SequenceScene result;
    result.id = id;
    result.duration_ms = duration;
    result.elements = std::move(elements);
    return result;
}

} // namespace

TEST_CASE("A static title screen waits until it is advanced", "[sequence]")
{
    World world;
    const auto art = world.asset(AssetKind::texture);
    world.add({"title", false, true, {},
               {scene("main", 0, {picture(SequenceElementType::background, art), words("PLAY")})}});
    REQUIRE(world.player.start("title", world.hero));
    CHECK(world.player.blocks_input());
    world.run(1h);
    REQUIRE(world.player.active());
    const auto views = world.player.elements();
    REQUIRE(views.size() == 2);
    CHECK(views[0].sprite == art);
    CHECK(views[1].text == "PLAY");
    CHECK_FALSE(world.player.skip());
    REQUIRE(world.player.advance());
    CHECK_FALSE(world.player.active());
    CHECK_FALSE(world.player.blocks_input());
    world.run(0ms);
    CHECK(world.completed == std::vector<std::string>{"title"});
}

TEST_CASE("An animated title screen moves, fades and cycles frames", "[sequence]")
{
    World world;
    const auto first = world.asset(AssetKind::sprite);
    const auto second = world.asset(AssetKind::sprite);
    auto info = metadata(AssetKind::animation);
    info.dependencies = {{first, std::string{animation_sprite_role}},
                         {second, std::string{animation_sprite_role}}};
    AnimationData frames;
    frames.frames = {{first, 100, {}}, {second, 100, {}}};
    REQUIRE(world.registry.register_asset(
        std::make_shared<const AnimationDefinition>(info, frames)));
    auto flame = picture(SequenceElementType::animation, info.id);
    flame.start_ms = 100;
    flame.move_to = Vec2i{100, 50};
    flame.move_ms = 1000;
    auto main = scene("main", 0, {flame});
    main.transition_ms = 200;
    world.add({"title", false, true, {}, {main}});

    REQUIRE(world.player.start("title", world.hero));
    CHECK(world.player.fade() == 0.0F);
    CHECK(world.player.elements().empty());
    world.run(100ms);
    CHECK(world.player.fade() == 0.5F);
    CHECK(world.player.elements().at(0).sprite == first);
    world.run(100ms);
    CHECK(world.player.elements().at(0).sprite == second);
    CHECK(world.player.elements().at(0).position.x == 10.0F);
    world.run(100ms);
    CHECK(world.player.elements().at(0).sprite == first);
    REQUIRE(world.player.advance()); // Completes the movement.
    CHECK(world.player.elements().at(0).position.y == 50.0F);
    CHECK(world.player.active());
    REQUIRE(world.player.advance());
    CHECK_FALSE(world.player.active());
}

TEST_CASE("Timed scenes reveal text, carry time over and run events", "[sequence]")
{
    World world;
    auto one = scene("one", 1000, {words("h\xC3\xA9llo", 10)});
    one.event = world.add_log("one");
    auto two = scene("two", 1000);
    two.event = world.add_log("two");
    two.audio = world.asset(AssetKind::audio);
    world.add({"intro", false, true, {}, {one, two}});

    REQUIRE(world.player.start("intro", world.hero));
    CHECK_FALSE(world.player.start("intro", world.hero));
    world.run(200ms);
    CHECK(world.log == std::vector<std::string>{"one"});
    CHECK(world.player.elements().at(0).text == "h\xC3\xA9");
    world.run(1000ms);
    REQUIRE(world.player.scene()->id == "two");
    CHECK(world.player.scene()->audio == two.audio);
    CHECK_FALSE(world.player.advance()); // Timed, with nothing left to show.
    world.run(799ms);
    CHECK(world.player.active());
    world.run(1ms);
    CHECK_FALSE(world.player.active());
    CHECK(world.log == std::vector<std::string>{"one", "two"});
    CHECK(world.completed == std::vector<std::string>{"intro"});
    CHECK_FALSE(world.player.update(-1ms));
}

TEST_CASE("A large step passes every timed scene once", "[sequence]")
{
    World world;
    auto one = scene("one", 10);
    one.event = world.add_log("one");
    auto two = scene("two", 10);
    two.event = world.add_log("two");
    world.add({"intro", false, true, {}, {one, two}});
    REQUIRE(world.player.start("intro", world.hero));
    world.run(1h);
    CHECK(world.log == std::vector<std::string>{"one", "two"});
    CHECK(world.completed == std::vector<std::string>{"intro"});
}

TEST_CASE("Skipping runs the skip event and completes", "[sequence]")
{
    World world;
    world.add_talk();
    auto one = scene("one");
    one.dialogue = "talk";
    auto two = scene("two", 1000);
    two.event = world.add_log("two");
    world.add({"cut", true, false, world.add_log("skipped"), {one, two}});
    REQUIRE(world.player.start("cut", world.hero));
    CHECK_FALSE(world.player.blocks_input());
    REQUIRE(world.player.skip());
    CHECK_FALSE(world.player.active());
    CHECK_FALSE(world.dialogue.active());
    world.run(0ms);
    CHECK(world.log == std::vector<std::string>{"skipped"});
    CHECK(world.completed == std::vector<std::string>{"cut"});
}

TEST_CASE("A scene waits for its dialogue", "[sequence]")
{
    World world;
    world.add_talk();
    auto one = scene("one");
    one.dialogue = "talk";
    world.add({"cut", false, true, {}, {one}});
    REQUIRE(world.player.start("cut", world.hero));
    REQUIRE(world.dialogue.active());
    world.run(1h);
    CHECK(world.player.active());
    CHECK_FALSE(world.player.advance());
    REQUIRE(world.dialogue.advance());
    world.run(0ms);
    CHECK_FALSE(world.player.active());
    CHECK(world.completed == std::vector<std::string>{"cut"});

    REQUIRE(world.player.start("cut", world.hero));
    world.player.cancel();
    CHECK_FALSE(world.dialogue.active());
}

TEST_CASE("A sequence controls the camera", "[sequence]")
{
    World world;
    auto one = scene("one", 100);
    one.camera = SequenceCamera{{1000, 500}, 0};
    auto two = scene("two", 1000);
    two.camera = SequenceCamera{{2000, 500}, 100};
    world.add({"pan", false, true, {}, {one, two}});
    REQUIRE(world.player.start("pan", world.hero));
    CHECK(world.camera.center().x == 1000.0F);
    world.run(150ms);
    CHECK(world.camera.center().x == 1500.0F);
    world.run(50ms);
    CHECK(world.camera.center().x == 2000.0F);

    SequencePlayer without{world.registry, world.events};
    CHECK_FALSE(without.start("pan", world.hero));
    CHECK_FALSE(without.active());
}

TEST_CASE("Events can start sequences", "[sequence]")
{
    World world;
    world.add({"end", false, true, {}, {scene("credits")}});
    EventRequest request;
    request.event = {DefinitionScope::asset, world.add_event("sequence.start", "key", "end")};
    request.actor = world.hero;
    REQUIRE(world.events.start(request));
    REQUIRE(world.events.update(0ms));
    CHECK(world.player.active());
    CHECK_FALSE(world.player.start("missing", world.hero));
}

TEST_CASE("Sequences are validated and round trip", "[sequence]")
{
    World world;
    world.add_talk();
    auto main = scene("main", 500, {words("THE END", 5)});
    main.elements.push_back(picture(SequenceElementType::sprite, world.asset(AssetKind::sprite)));
    main.elements.back().position = {-4, 8};
    main.elements.back().move_to = Vec2i{4, 8};
    main.elements.back().move_ms = 20;
    main.dialogue = "talk";
    main.camera = SequenceCamera{{1, 2}, 3};
    const auto made = world.add({"end", true, false, world.add_log("x"), {main}});
    CHECK(SequenceReferenceValidator{}.validate(world.registry).empty());

    const JsonSequenceDefinitionCodec codec;
    const auto text = codec.serialize(*made);
    REQUIRE(text);
    const auto read = codec.deserialize(text.value());
    REQUIRE(read);
    CHECK(std::dynamic_pointer_cast<const SequenceDefinition>(read.value())->data() ==
          made->data());
    auto unknown = text.value();
    unknown.replace(unknown.find("\"skippable\""), 11, "\"skipable\"");
    CHECK_FALSE(codec.deserialize(unknown));

    const auto invalid = [](SequenceData data) {
        return !SequenceDefinition{metadata(AssetKind::sequence_definition), std::move(data)}
                    .validate();
    };
    CHECK(invalid({"", false, true, {}, {scene("a")}}));
    CHECK(invalid({"k", false, true, {}, {}}));
    CHECK(invalid({"k", false, true, {}, {scene("a"), scene("a")}}));
    CHECK(invalid({"k", false, true, {}, {scene("a", 0, {words("")})}}));

    auto broken = scene("a", 0, {picture(SequenceElementType::animation, new_id())});
    world.add({"broken", false, true, {}, {broken}});
    CHECK(SequenceReferenceValidator{}.validate(world.registry).size() == 1);
    CHECK_FALSE(world.player.start("broken", world.hero));
}

TEST_CASE("A sequence leaves a later dialogue alone", "[sequence]")
{
    World world;
    world.add_talk();
    auto one = scene("one");
    one.dialogue = "talk";
    world.add({"cut", true, true, {}, {one}});

    // The scene's conversation ends and another starts before the next update.
    REQUIRE(world.player.start("cut", world.hero));
    REQUIRE(world.dialogue.advance());
    REQUIRE(world.dialogue.start("talk", world.hero));
    world.run(0ms);
    CHECK_FALSE(world.player.active());
    CHECK(world.dialogue.active());
    world.dialogue.cancel();

    // Skipping and cancelling do not end it either.
    for (const bool skip : {true, false}) {
        REQUIRE(world.player.start("cut", world.hero));
        world.dialogue.cancel();
        REQUIRE(world.dialogue.start("talk", world.hero));
        if (skip) {
            REQUIRE(world.player.skip());
        } else {
            world.player.cancel();
        }
        CHECK(world.dialogue.active());
        world.dialogue.cancel();
    }
}
