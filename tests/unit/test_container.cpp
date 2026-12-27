#include <retroforge/engine/container.hpp>

#include <retroforge/core/asset_registry.hpp>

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
    AssetId coin;
    AssetId key;

    Fixture()
    {
        REQUIRE(register_built_in_components(components));
        const auto layout = add(std::make_shared<const EquipmentLayout>(
            metadata(AssetKind::equipment_layout), EquipmentLayoutData{{"hand"}, {"weapon"}}));
        ItemData item;
        item.stack_limit = 10;
        item.weight = 1;
        coin = add(std::make_shared<const ItemDefinition>(
            metadata(AssetKind::item_definition), item));
        key = add(std::make_shared<const ItemDefinition>(
            metadata(AssetKind::item_definition), ItemData{}));
        CharacterData data;
        data.interactions = {"open"};
        const auto definition = add(std::make_shared<const CharacterDefinition>(
            metadata(AssetKind::character_definition, {{layout, "layout"}}), data));
        auto made = Character::create(registry, definition);
        REQUIRE(made);
        hero = std::move(made.value());
    }

    AssetId add(std::shared_ptr<const AssetDefinition> asset)
    {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }

    std::shared_ptr<const ContainerDefinition> definition(ContainerData data)
    {
        data.contents = {{"coins", 8}};
        return std::make_shared<const ContainerDefinition>(
            metadata(AssetKind::container_definition,
                     {{coin, "content.coins"}, {key, "key"}}),
            std::move(data));
    }

    std::unique_ptr<Container> chest(ContainerData data = {})
    {
        auto made = Container::create(registry, add(definition(std::move(data))));
        REQUIRE(made);
        return std::move(made.value());
    }

    void limit_weight(std::uint64_t most)
    {
        InventoryLimits limits;
        limits.max_weight = most;
        REQUIRE(hero->inventory().set_limits(limits));
    }
};

template <typename Value>
std::string code(const Result<Value>& result)
{
    return result ? std::string{} : result.error().code;
}

} // namespace

TEST_CASE("items move both ways only while open and failures change nothing", "[container]")
{
    Fixture f;
    auto chest = f.chest();
    Inventory& bag = f.hero->inventory();
    const auto stack = chest->contents().stacks().front().instance_id;
    CHECK(code(chest->take(bag, stack, 3)) == "container.not_open");
    CHECK(code(chest->collect_all(bag)) == "container.not_open");
    REQUIRE(chest->open());

    int changes = 0;
    chest->set_contents_listener([&](const InventoryEvent&) { ++changes; });
    REQUIRE(chest->take(bag, stack, 3));
    CHECK(bag.count(f.coin) == 3);
    CHECK(chest->contents().count(f.coin) == 5);
    REQUIRE(chest->put(bag, bag.stacks().front().instance_id, 1));
    CHECK(bag.count(f.coin) == 2);
    CHECK(chest->contents().count(f.coin) == 6);
    CHECK(changes == 2);

    f.limit_weight(2);
    CHECK_FALSE(chest->take(bag, stack, 1));
    CHECK_FALSE(chest->put(bag, bag.stacks().front().instance_id, 3));
    CHECK(bag.count(f.coin) == 2);
    CHECK(chest->contents().count(f.coin) == 6);
}

TEST_CASE("collection moves as much as fits and keeps the rest", "[container]")
{
    Fixture f;
    auto chest = f.chest();
    REQUIRE(chest->open());
    f.limit_weight(5);
    const auto moved = chest->collect_all(f.hero->inventory());
    REQUIRE(moved);
    CHECK(moved.value() == 5);
    CHECK(f.hero->inventory().count(f.coin) == 5);
    CHECK(chest->contents().count(f.coin) == 3);
}

TEST_CASE("a locked container needs its key", "[container]")
{
    Fixture f;
    ContainerData data;
    data.locked = true;
    data.consume_key = true;
    auto chest = f.chest(data);
    Inventory& bag = f.hero->inventory();
    std::vector<ContainerEventType> events;
    chest->set_listener([&](const ContainerEvent& event) { events.push_back(event.type); });

    CHECK(code(chest->open()) == "container.locked");
    CHECK(code(chest->unlock(bag)) == "container.locked");
    REQUIRE(bag.add(f.key, 1));
    REQUIRE(chest->unlock(bag));
    CHECK(bag.count(f.key) == 0);
    REQUIRE(chest->open());
    CHECK(code(chest->lock(bag)) == "container.cannot_lock");
    chest->close();
    CHECK(code(chest->lock(bag)) == "container.locked");
    REQUIRE(bag.add(f.key, 1));
    REQUIRE(chest->lock(bag));
    CHECK(events == std::vector{ContainerEventType::unlocked, ContainerEventType::opened,
                                ContainerEventType::closed, ContainerEventType::locked});
}

TEST_CASE("contents and state persist through a save", "[container]")
{
    Fixture f;
    auto chest = f.chest();
    REQUIRE(chest->open());
    REQUIRE(chest->take(f.hero->inventory(), chest->contents().stacks().front().instance_id, 3));
    const auto saved = chest->serialize();
    REQUIRE(saved);

    const auto restored = Container::restore(f.registry, saved.value());
    REQUIRE(restored);
    CHECK(restored.value()->instance_id() == chest->instance_id());
    CHECK(restored.value()->opened());
    CHECK_FALSE(restored.value()->locked());
    CHECK(restored.value()->contents().stacks() == chest->contents().stacks());
    CHECK(code(Container::restore(f.registry, "{}")) == "container.invalid_document");
}

TEST_CASE("a container opens through an interaction", "[container]")
{
    Fixture f;
    ContainerData data;
    data.locked = true;
    data.consume_key = true;
    data.auto_collect = true;
    auto chest = f.chest(data);

    const auto place = [&] {
        const auto id = f.entities.create();
        REQUIRE(f.components.attach<TransformComponent>(id, TransformComponent{}));
        return id;
    };
    const auto actor = place();
    CharacterReferenceComponent who;
    who.character_id = f.hero->instance_id();
    REQUIRE(f.components.attach<CharacterReferenceComponent>(actor, who));
    const auto target = place();
    InteractionComponent interaction;
    interaction.action = "open";
    interaction.range = 10;
    interaction.required_items = {f.key};
    REQUIRE(f.components.attach<InteractionComponent>(target, interaction));

    int reported = 0;
    f.system.set_listener([&](const InteractionEvent&) { ++reported; });
    const auto open = [&] {
        return open_container(*chest, f.system, f.components, *f.hero, actor, target, {1, 0});
    };
    CHECK(code(open()) == "container.wrong_target");
    ContainerReferenceComponent which;
    which.container_id = chest->instance_id();
    REQUIRE(f.components.attach<ContainerReferenceComponent>(target, which));

    CHECK(code(open()) == "interaction.requirement_not_met");
    f.components.find<InteractionComponent>(target)->required_items.clear();
    CHECK(code(open()) == "container.locked");
    CHECK(reported == 0);
    CHECK(chest->locked());

    f.components.find<InteractionComponent>(target)->required_items = {f.key};
    REQUIRE(f.hero->inventory().add(f.key, 1));
    const auto opened = open();
    REQUIRE(opened);
    CHECK(opened.value().collected == 8);
    CHECK(reported == 1);
    CHECK(chest->opened());
    CHECK(f.hero->inventory().count(f.key) == 0);
    CHECK(f.hero->inventory().count(f.coin) == 8);
}

TEST_CASE("closing from a listener stops collection", "[container]")
{
    Fixture f;
    auto chest = f.chest();
    REQUIRE(chest->open());
    // Room for five, so the eight coins move in more than one transfer.
    f.limit_weight(5);
    chest->set_contents_listener([&](const InventoryEvent&) { chest->close(); });
    const auto moved = chest->collect_all(f.hero->inventory());
    REQUIRE(moved);
    CHECK(moved.value() == 4);
    CHECK(f.hero->inventory().count(f.coin) == 4);
    CHECK(chest->contents().count(f.coin) == 4);
}

TEST_CASE("an opened listener may close the container before collection", "[container]")
{
    Fixture f;
    ContainerData data;
    data.auto_collect = true;
    auto chest = f.chest(data);
    const auto actor = f.entities.create();
    REQUIRE(f.components.attach<TransformComponent>(actor, TransformComponent{}));
    CharacterReferenceComponent who;
    who.character_id = f.hero->instance_id();
    REQUIRE(f.components.attach<CharacterReferenceComponent>(actor, who));
    const auto target = f.entities.create();
    REQUIRE(f.components.attach<TransformComponent>(target, TransformComponent{}));
    InteractionComponent interaction;
    interaction.action = "open";
    REQUIRE(f.components.attach<InteractionComponent>(target, interaction));
    ContainerReferenceComponent which;
    which.container_id = chest->instance_id();
    REQUIRE(f.components.attach<ContainerReferenceComponent>(target, which));
    chest->set_listener([&](const ContainerEvent& event) {
        if (event.type == ContainerEventType::opened) chest->close();
    });

    const auto opened =
        open_container(*chest, f.system, f.components, *f.hero, actor, target, {1, 0});
    REQUIRE(opened);
    CHECK(opened.value().collected == 0);
    CHECK_FALSE(chest->opened());
    CHECK(chest->contents().count(f.coin) == 8);
}

TEST_CASE("container definitions round trip and reject bad data", "[container]")
{
    Fixture f;
    ContainerData data;
    data.locked = true;
    data.max_stacks = 4;
    const auto made = f.definition(data);
    const JsonContainerDefinitionCodec codec;
    const auto text = codec.serialize(*made);
    REQUIRE(text);
    const auto read = codec.deserialize(text.value());
    REQUIRE(read);
    CHECK(std::dynamic_pointer_cast<const ContainerDefinition>(read.value())->data() ==
          made->data());

    CHECK(code(ContainerDefinition(metadata(AssetKind::container_definition), data).validate()) ==
          "invalid_container_lock");
    data.locked = false;
    data.contents = {{"missing", 1}};
    CHECK(code(ContainerDefinition(metadata(AssetKind::container_definition), data).validate()) ==
          "invalid_container_contents");

    const auto wrong = f.add(std::make_shared<const ContainerDefinition>(
        metadata(AssetKind::container_definition, {{f.add(made), "sprite"}}), ContainerData{}));
    const auto report = ContainerReferenceValidator{}.validate(f.registry);
    REQUIRE(report.messages().size() == 1);
    CHECK(report.messages().front().asset_id == wrong);
}
