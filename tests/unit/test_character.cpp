#include <retroforge/engine/character.hpp>
#include <retroforge/engine/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <fstream>
#include <memory>
#include <sstream>
#include <string>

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
    AssetId layout = add(std::make_shared<const EquipmentLayout>(
        metadata(AssetKind::equipment_layout), EquipmentLayoutData{{"hand"}, {"weapon"}}));
    CharacterData data{{{"strength", 5}}, 20, movement_capability::walk, {"talk"},
                       "follower",        4,  50};
    AssetId hero = add(std::make_shared<const CharacterDefinition>(
        metadata(AssetKind::character_definition, {{layout, "layout"}}), data));
    AssetId sword = add_sword();

    AssetId add(std::shared_ptr<const AssetDefinition> asset)
    {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }

    AssetId add_sword()
    {
        ItemData item;
        item.equipment = "weapon";
        item.weight = 8;
        item.max_durability = 10;
        const auto id = add(std::make_shared<const ItemDefinition>(
            metadata(AssetKind::item_definition), item));
        EquipmentData equipment;
        equipment.slots = {"hand"};
        equipment.requirements = {{"strength", 5}};
        equipment.modifiers = {{"strength", 2}};
        add(std::make_shared<const EquipmentDefinition>(
            metadata(AssetKind::equipment_definition, {{id, "item"}, {layout, "layout"}}),
            equipment));
        return id;
    }

    std::unique_ptr<Character> make()
    {
        auto made = Character::create(registry, hero);
        REQUIRE(made);
        return std::move(made.value());
    }
};

AssetId give(Character& character, const AssetId& item)
{
    REQUIRE(character.inventory().add(item, 1));
    return character.inventory().find_item(item).back().instance_id;
}

struct Walker final : CharacterController {
    CharacterControl from;
    explicit Walker(CharacterControl source) : from(source) {}
    CharacterControl source() const noexcept override { return from; }
    MovementCommand command(const Character&) override { return {}; }
};

} // namespace

TEST_CASE("Characters are created from definitions", "[character]")
{
    Fixture f;
    const auto first = f.make();
    const auto second = f.make();
    CHECK(first->instance_id() != second->instance_id());
    CHECK(first->health() == 20);
    CHECK(first->base_statistics() == f.data.statistics);
    CHECK(first->movement_capabilities() == movement_capability::walk);
    CHECK(first->inventory().limits().max_stacks == 4u);
    CHECK(first->inventory().limits().max_weight == 50u);
    CHECK(first->ai_state().behavior == "follower");
    CHECK(first->can_interact("talk"));
    CHECK_FALSE(first->can_interact("fly"));
    CHECK_FALSE(Character::create(f.registry, f.layout));
}

TEST_CASE("Runtime values change and equipment raises statistics", "[character]")
{
    Fixture f;
    const auto hero = f.make();
    const auto sword = give(*hero, f.sword);
    REQUIRE(hero->set_statistic("strength", 4));
    CHECK_FALSE(hero->equip(sword, "hand"));
    REQUIRE(hero->set_statistic("strength", 5));
    REQUIRE(hero->equip(sword, "hand"));
    CHECK(hero->statistics().value().at("strength") == 7);
    CHECK(hero->base_statistics().at("strength") == 5);
    CHECK_FALSE(hero->set_statistic(" ", 1));
    CHECK_FALSE(hero->set_health(21));
    REQUIRE(hero->set_health(0));
    CHECK_FALSE(hero->set_movement_capabilities(1U << 31));
    CHECK_FALSE(hero->set_ai_state({CharacterAiMode::follow, "", {}}));
    CHECK_FALSE(hero->set_ai_state({CharacterAiMode::follow, "", hero->instance_id()}));
    REQUIRE(hero->unequip("hand"));
    CHECK(hero->statistics().value().at("strength") == 5);
}

TEST_CASE("Controllers only drive characters that accept them", "[character]")
{
    Fixture f;
    const auto hero = f.make();
    Walker human{CharacterControl::human};
    Walker ai{CharacterControl::ai};
    CHECK_FALSE(control_character(*hero, human));
    hero->set_control(CharacterControl::human);
    CHECK(control_character(*hero, human));
    CHECK_FALSE(control_character(*hero, ai));
    hero->set_control(CharacterControl::ai);
    CHECK(control_character(*hero, ai));
    hero->set_available(false);
    CHECK_FALSE(control_character(*hero, ai));
}

TEST_CASE("Character state is saved and restored", "[character]")
{
    Fixture f;
    const auto hero = f.make();
    const auto friend_character = f.make();
    REQUIRE(hero->equip(give(*hero, f.sword), "hand"));
    REQUIRE(hero->equipment().set_durability("hand", 3));
    REQUIRE(hero->equipment().set_restrictions({{}, {"armor"}}));
    give(*hero, f.sword);
    REQUIRE(hero->set_statistic("strength", 1)); // Below the requirement.
    REQUIRE(hero->set_health(9));
    REQUIRE(hero->set_movement_capabilities(movement_capability::swim));
    hero->set_available(false);
    hero->set_control(CharacterControl::ai);
    REQUIRE(hero->set_ai_state(
        {CharacterAiMode::follow, "guard", friend_character->instance_id()}));

    const auto saved = hero->serialize();
    REQUIRE(saved);
    const auto restored = Character::restore(f.registry, saved.value());
    REQUIRE(restored);
    const Character& copy = *restored.value();
    CHECK(copy.instance_id() == hero->instance_id());
    CHECK(copy.base_statistics() == hero->base_statistics());
    CHECK(copy.health() == 9);
    CHECK(copy.movement_capabilities() == movement_capability::swim);
    CHECK_FALSE(copy.available());
    CHECK(copy.control() == CharacterControl::ai);
    CHECK(copy.ai_state() == hero->ai_state());
    CHECK(copy.inventory().stacks() == hero->inventory().stacks());
    CHECK(copy.inventory().limits() == hero->inventory().limits());
    CHECK(copy.equipment().items() == hero->equipment().items());
    CHECK(copy.equipment().restrictions() == hero->equipment().restrictions());
}

TEST_CASE("Invalid saves and duplicated items are rejected", "[character]")
{
    using Json = nlohmann::json;
    Fixture f;
    const auto hero = f.make();
    const auto sword = give(*hero, f.sword);
    const auto held = *hero->inventory().find(sword);
    REQUIRE(hero->equip(sword, "hand"));
    const auto good = Json::parse(hero->serialize().value());

    CHECK_FALSE(Character::restore(f.registry, "{}"));
    auto bad = good;
    bad["character"]["health"] = 21;
    CHECK_FALSE(Character::restore(f.registry, bad.dump()));
    bad = good;
    auto entry = bad["character"]["equipment"]["equipment"]["items"]["hand"];
    entry["quantity"] = 1;
    bad["character"]["inventory"]["inventory"]["items"].push_back(entry);
    CHECK_FALSE(Character::restore(f.registry, bad.dump()));
    bad = good;
    bad["character"]["equipment"]["equipment"]["items"]["tail"] = entry;
    CHECK_FALSE(Character::restore(f.registry, bad.dump()));

    // A failed load changes nothing.
    const auto before = hero->equipment().items();
    CHECK_FALSE(hero->equipment().load("{}", hero->inventory()));
    CHECK(hero->equipment().items() == before);

    REQUIRE(hero->inventory().add(held));
    CHECK_FALSE(hero->serialize());
}

TEST_CASE("Character identity persists across map transitions", "[character]")
{
    Fixture f;
    const auto hero = f.make();
    EntityManager entities;
    ComponentManager components{entities};
    CollisionSystem collisions{entities, components};
    MovementSystem movement{entities, components, collisions};
    World world{entities, components, movement};
    REQUIRE(register_built_in_components(components));

    const auto piece_id = f.add([] {
        MapPieceData piece;
        piece.map.size = {4, 3};
        piece.map.layers = {{"ground", TileLayer::ground, true, false,
                             std::vector<std::uint32_t>(12, 0)}};
        piece.entry_points = {{"west", {4, 24}}};
        piece.exit_points = {{"east", {63, 24}}};
        return std::make_shared<const MapPieceDefinition>(
            metadata(AssetKind::map_piece), piece);
    }());
    WorldData data;
    data.pieces = {{"hall", piece_id, {0, 0}}, {"cave", piece_id, {64, 0}}};
    data.connections = {{"in", "hall", "east", "cave", "west"}};

    const auto player = entities.create({"player", std::nullopt});
    REQUIRE(components.attach<TransformComponent>(player));
    REQUIRE(components.attach<CharacterReferenceComponent>(
        player, CharacterReferenceComponent{}));
    components.find<CharacterReferenceComponent>(player)->character_id = hero->instance_id();
    REQUIRE(world.open(data, f.registry));
    REQUIRE(world.enter(player, "hall", "west"));
    REQUIRE(world.take_exit(player, "east"));
    CHECK(world.current_instance() == "cave");
    const auto* reference = components.find<CharacterReferenceComponent>(player);
    REQUIRE(reference);
    CHECK(reference->character_id == hero->instance_id());
}

TEST_CASE("Character definitions serialize and validate", "[character]")
{
    const JsonCharacterDefinitionCodec codec;
    std::ifstream file(std::string(RETROFORGE_SAMPLES_DIR) + "/characters/hero.character.json");
    std::stringstream text;
    text << file.rdbuf();
    const auto loaded = codec.deserialize(text.str());
    REQUIRE(loaded);
    const auto written = codec.serialize(*loaded.value());
    REQUIRE(written);
    const auto again = codec.deserialize(written.value());
    REQUIRE(again);
    CHECK(dynamic_cast<const CharacterDefinition&>(*again.value()).data() ==
          dynamic_cast<const CharacterDefinition&>(*loaded.value()).data());

    Fixture f;
    const auto report = [&](std::vector<AssetDependency> dependencies, CharacterData data) {
        const CharacterDefinition character{
            metadata(AssetKind::character_definition, std::move(dependencies)), data};
        return character.validate();
    };
    CHECK(report({{f.layout, "layout"}}, f.data));
    CHECK_FALSE(report({}, f.data));
    CHECK_FALSE(report({{f.layout, "layout"}, {f.sword, "animation."}}, f.data));
    auto data = f.data;
    data.max_health = 0;
    CHECK_FALSE(report({{f.layout, "layout"}}, data));

    f.add(std::make_shared<const CharacterDefinition>(
        metadata(AssetKind::character_definition,
                 {{f.layout, "layout"}, {f.sword, "animation.walk"}}),
        f.data));
    CHECK(CharacterReferenceValidator{}.validate(f.registry).size() == 1);
}
