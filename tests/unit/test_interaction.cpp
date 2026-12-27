#include <retroforge/engine/interaction.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

AssetMetadata metadata(AssetKind kind, std::vector<AssetDependency> dependencies = {})
{
    AssetMetadata info;
    info.id = AssetId::generate().value();
    info.kind = kind;
    info.display_name = "test";
    info.dependencies = std::move(dependencies);
    return info;
}

struct Fixture {
    AssetRegistry registry;
    EntityManager entities;
    ComponentManager components{entities};
    InteractionSystem system{entities, components};
    std::unique_ptr<Character> hero;
    EntityId actor;
    AssetId key;

    Fixture()
    {
        REQUIRE(register_built_in_components(components));
        const auto layout = add(std::make_shared<const EquipmentLayout>(
            metadata(AssetKind::equipment_layout),
            EquipmentLayoutData{{"hand"}, {"weapon"}}));
        key = add(std::make_shared<const ItemDefinition>(metadata(AssetKind::item_definition),
                                                         ItemData{}));
        CharacterData data;
        data.statistics = {{"strength", 5}};
        data.interactions = {"talk", "open"};
        const auto definition = add(std::make_shared<const CharacterDefinition>(
            metadata(AssetKind::character_definition, {{layout, "layout"}}), data));
        auto made = Character::create(registry, definition);
        REQUIRE(made);
        hero = std::move(made.value());
        actor = place({0, 0});
        CharacterReferenceComponent reference;
        reference.character_id = hero->instance_id();
        REQUIRE(components.attach<CharacterReferenceComponent>(actor, reference));
    }

    AssetId add(std::shared_ptr<const AssetDefinition> asset)
    {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }

    EntityId place(Vec2f position)
    {
        const auto id = entities.create();
        TransformComponent transform;
        transform.position = position;
        REQUIRE(components.attach<TransformComponent>(id, transform));
        return id;
    }

    InteractionComponent& target(Vec2f position, std::string action = "talk", float range = 10)
    {
        last = place(position);
        InteractionComponent component;
        component.action = std::move(action);
        component.range = range;
        auto attached = components.attach<InteractionComponent>(last, std::move(component));
        REQUIRE(attached);
        return *attached.value();
    }
    EntityId last;

    std::string refusal(EntityId id, const std::string& action = "talk", Vec2f facing = {1, 0})
    {
        const auto result = system.check(*hero, actor, id, action, facing);
        return result ? std::string{} : result.error().code;
    }
};

} // namespace

TEST_CASE("interaction range is inclusive and measured between collider centres",
          "[interaction]")
{
    Fixture f;
    f.target({6, 8});
    CHECK(f.refusal(f.last).empty());
    f.components.find<TransformComponent>(f.last)->position = {11, 0};
    CHECK(f.refusal(f.last) == "interaction.out_of_range");

    ColliderComponent collider;
    collider.bounds = {{-4, -2}, {0, 2}}; // Centre is 2 left of the position.
    REQUIRE(f.components.attach<ColliderComponent>(f.last, collider));
    CHECK(f.refusal(f.last).empty());

    f.components.find<InteractionComponent>(f.last)->range = -1;
    CHECK(f.refusal(f.last) == "interaction.out_of_range");
}

TEST_CASE("nearby interactions are listed nearest first with prompts", "[interaction]")
{
    Fixture f;
    auto& far = f.target({9, 0});
    const auto far_id = f.last;
    far.prompt = "Talk";
    Interaction open;
    open.action = "open";
    open.range = 20;
    far.additional = {open, open}; // A repeat is listed once.
    f.target({3, 0});
    const auto near_id = f.last;
    f.target({50, 0});
    f.target({0, 3}); // Same distance as near, created later.
    const auto tied_id = f.last;

    const auto found = f.system.candidates(*f.hero, f.actor, {1, 0});
    REQUIRE(found.size() == 4);
    CHECK(found[0].target == near_id);
    CHECK(found[1].target == tied_id);
    CHECK(found[2].target == far_id);
    CHECK(found[2].action == "talk");
    CHECK(found[2].prompt == "Talk");
    CHECK(found[2].distance == 9.0F);
    CHECK(found[3].action == "open");
}

TEST_CASE("interaction direction restricts facing and the side of the target",
          "[interaction]")
{
    Fixture f;
    auto& component = f.target({5, 0});
    component.must_face = true;
    CHECK(f.refusal(f.last, "talk", {1, 0}).empty());
    CHECK(f.refusal(f.last, "talk", {1, 1}).empty()); // Exactly 45 degrees.
    CHECK(f.refusal(f.last, "talk", {0, 1}) == "interaction.wrong_direction");
    CHECK(f.refusal(f.last, "talk", {-1, 0}) == "interaction.wrong_direction");
    CHECK(f.refusal(f.last, "talk", {}) == "interaction.wrong_direction");

    component.must_face = false;
    component.side = {-1, 0}; // The actor is left of the target.
    CHECK(f.refusal(f.last).empty());
    component.side = {1, 0};
    CHECK(f.refusal(f.last) == "interaction.wrong_direction");
}

TEST_CASE("interaction availability and restrictions are reported", "[interaction]")
{
    Fixture f;
    auto& component = f.target({1, 0});
    const auto id = f.last;

    component.enabled = false;
    CHECK(f.refusal(id) == "interaction.disabled");
    component.enabled = true;
    CHECK(f.refusal(id, "open") == "interaction.not_offered");
    component.action = "pray";
    CHECK(f.refusal(id, "pray") == "interaction.not_allowed");
    component.action = "talk";

    component.required_statistics = {{"strength", 6}};
    CHECK(f.refusal(id) == "interaction.requirement_not_met");
    REQUIRE(f.hero->set_statistic("strength", 6));
    CHECK(f.refusal(id).empty());

    component.required_items = {f.key};
    CHECK(f.refusal(id) == "interaction.requirement_not_met");
    REQUIRE(f.hero->inventory().add(f.key, 1));
    CHECK(f.refusal(id).empty());
    CHECK(f.hero->inventory().count(f.key) == 1);

    f.hero->set_available(false);
    CHECK(f.refusal(id) == "interaction.character_unavailable");
    f.hero->set_available(true);

    CHECK(f.refusal(f.actor) == "interaction.invalid_target");
    REQUIRE(f.entities.set_active(id, false));
    CHECK(f.refusal(id) == "interaction.invalid_target");
    CHECK(f.system.candidates(*f.hero, f.actor, {1, 0}).empty());
    REQUIRE(f.entities.set_active(f.actor, false));
    CHECK(f.refusal(id) == "interaction.invalid_actor");
}

TEST_CASE("an entity not standing for the character cannot act", "[interaction]")
{
    Fixture f;
    f.target({1, 0});
    f.components.find<CharacterReferenceComponent>(f.actor)->character_id =
        AssetId::generate().value();
    CHECK(f.refusal(f.last) == "interaction.invalid_actor");
    CHECK(f.system.candidates(*f.hero, f.actor, {1, 0}).empty());
}

TEST_CASE("interaction events reach the target then the listener", "[interaction]")
{
    Fixture f;
    auto& component = f.target({1, 0});
    const auto id = f.last;
    std::vector<std::string> log;
    EventReceiverComponent receiver;
    receiver.handler = [&](EntityId from, std::string_view action) {
        CHECK(from == f.actor);
        log.push_back("target " + std::string(action));
        component.action = "changed";
    };
    REQUIRE(f.components.attach<EventReceiverComponent>(id, receiver));
    f.system.set_listener([&](const InteractionEvent& event) {
        log.push_back("listener " + event.action);
    });

    const auto done = f.system.interact(*f.hero, f.actor, id, component.action, {1, 0});
    REQUIRE(done);
    CHECK(done.value().actor == f.actor);
    CHECK(done.value().target == id);
    CHECK(done.value().character_id == f.hero->instance_id());
    CHECK(done.value().action == "talk");
    CHECK(log == std::vector<std::string>{"target talk", "listener talk"});

    CHECK_FALSE(f.system.interact(*f.hero, f.actor, id, "talk", {1, 0}));
    CHECK(log.size() == 2);
}

TEST_CASE("interaction callbacks may replace themselves", "[interaction]")
{
    Fixture f;
    f.target({1, 0});
    const auto id = f.last;
    int handled = 0;
    int heard = 0;
    const std::string text(64, 'x'); // Captured by value, so a freed callback is detected.
    EventReceiverComponent receiver;
    auto attached = f.components.attach<EventReceiverComponent>(id, receiver);
    REQUIRE(attached);
    EventReceiverComponent* stored = attached.value();
    stored->handler = [&handled, stored, text](EntityId, std::string_view) {
        stored->handler = {};
        handled += static_cast<int>(text.size());
    };
    f.system.set_listener([&f, &heard, text](const InteractionEvent&) {
        f.system.set_listener({});
        heard += static_cast<int>(text.size());
    });

    REQUIRE(f.system.interact(*f.hero, f.actor, id, "talk", {1, 0}));
    REQUIRE(f.system.interact(*f.hero, f.actor, id, "talk", {1, 0}));
    CHECK(handled == 64);
    CHECK(heard == 64);
}
