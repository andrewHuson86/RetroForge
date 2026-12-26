#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>

using namespace retroforge;
using namespace retroforge::core;

namespace {

// A 4 by 3 room (64 by 48 pixels) with a wall in its top left cell and a chest.
struct Fixture {
    engine::EntityManager entities;
    engine::ComponentManager components{entities};
    engine::CollisionSystem collisions{entities, components};
    engine::MovementSystem movement{entities, components, collisions};
    AssetRegistry registry;
    AssetId piece_id{AssetId::generate().value()};
    AssetId broken_id{AssetId::generate().value()};
    engine::World world{entities, components, movement};
    EntityId player;
    WorldData data;

    Fixture()
    {
        REQUIRE(engine::register_built_in_components(components));

        TileData wall;
        wall.collision.shape = TileCollisionShape::solid;
        AssetMetadata tile_meta;
        tile_meta.id = AssetId::generate().value();
        tile_meta.kind = AssetKind::tile;
        tile_meta.display_name = "Wall";
        tile_meta.dependencies = {{AssetId::generate().value(), "sprite"}};
        REQUIRE(registry.register_asset(std::make_shared<TileDefinition>(tile_meta, wall)));

        add_piece(piece_id, tile_meta.id);
        add_piece(broken_id, AssetId::generate().value()); // Its tile is missing.

        player = entities.create({"player", std::nullopt});
        REQUIRE(components.attach<engine::TransformComponent>(player));
        engine::HealthComponent health;
        health.current = 7;
        REQUIRE(components.attach<engine::HealthComponent>(player, health));

        data.pieces = {{"hall", piece_id, {0, 0}}, {"cave", piece_id, {64, 0}}};
        data.connections = {{"in", "hall", "east", "cave", "west"},
                            {"out", "cave", "west_exit", "hall", "east_entry"}};
        data.locations = {{"camp", "cave", {20, 24}}};
        data.objects = {{"hall_chest", "hall", "chest"}, {"cave_chest", "cave", "chest"}};
    }

    void add_piece(AssetId id, AssetId tile)
    {
        const auto object = AssetId::generate().value();
        AssetMetadata meta;
        meta.id = id;
        meta.kind = AssetKind::map_piece;
        meta.display_name = "Room";
        meta.dependencies = {{tile, "tile"}, {object, "object"}};
        MapPieceData piece;
        piece.map.size = {4, 3};
        piece.map.layers = {{"walls", TileLayer::ground, true, true,
                             {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}};
        piece.map.objects = {{"chest", object, {32, 16}}};
        piece.entry_points = {{"west", {4, 24}}, {"east_entry", {60, 24}}};
        piece.exit_points = {{"east", {63, 24}}, {"west_exit", {0, 24}}};
        REQUIRE(registry.register_asset(std::make_shared<MapPieceDefinition>(meta, piece)));
    }

    engine::TransformComponent& transform(EntityId id)
    {
        auto* found = components.find<engine::TransformComponent>(id);
        REQUIRE(found);
        return *found;
    }
};

} // namespace

TEST_CASE("Two connected pieces load at their world coordinates", "[world]")
{
    Fixture f;
    REQUIRE(f.world.open(f.data, f.registry));
    CHECK(f.world.current_instance().empty());
    CHECK_FALSE(f.world.find_object("hall_chest"));

    REQUIRE(f.world.enter(f.player, "hall", "west"));
    CHECK(f.transform(f.player).position == Vec2f{4.0F, 24.0F});
    REQUIRE(f.world.take_exit(f.player, "east"));
    CHECK(f.world.current_instance() == "cave");
    CHECK(f.transform(f.player).position == Vec2f{68.0F, 24.0F});

    const auto chest = f.world.find_object("cave_chest");
    REQUIRE(chest);
    CHECK(f.transform(chest.value()).position == Vec2f{96.0F, 16.0F});
    // The player, one collider and one chest per visited section.
    CHECK(f.entities.size() == 4);
    bool wall_moved = false;
    for (const auto id : f.entities.ids()) {
        if (f.components.find<engine::ColliderComponent>(id)) {
            wall_moved = f.transform(id).position == Vec2f{64.0F, 0.0F};
        }
    }
    CHECK(wall_moved);

    REQUIRE(f.world.enter_location(f.player, "camp"));
    CHECK(f.transform(f.player).position == Vec2f{84.0F, 24.0F});
}

TEST_CASE("Repeated transitions keep state and duplicate nothing", "[world]")
{
    Fixture f;
    REQUIRE(f.world.open(f.data, f.registry));
    REQUIRE(f.world.enter(f.player, "hall", "west"));
    const auto hall = f.world.find_object("hall_chest");
    REQUIRE(hall);
    f.transform(hall.value()).position = {10.0F, 11.0F};

    REQUIRE(f.world.take_exit(f.player, "east"));
    const auto cave = f.world.find_object("cave_chest");
    REQUIRE(cave);
    CHECK(cave.value() != hall.value());
    CHECK(f.transform(cave.value()).position == Vec2f{96.0F, 16.0F});
    CHECK_FALSE(f.entities.find(hall.value())->active);
    const auto count = f.entities.size();

    for (int trip = 0; trip < 5; ++trip) {
        REQUIRE(f.world.take_exit(f.player, "west_exit"));
        CHECK(f.entities.find(hall.value())->active);
        CHECK_FALSE(f.entities.find(cave.value())->active);
        REQUIRE(f.world.take_exit(f.player, "east"));
    }
    CHECK(f.entities.size() == count);
    CHECK(f.transform(hall.value()).position == Vec2f{10.0F, 11.0F});
    CHECK(f.components.find<engine::HealthComponent>(f.player)->current == 7);

    // A destroyed object is not spawned again; a disabled one stays disabled.
    REQUIRE(f.entities.destroy(cave.value()));
    REQUIRE(f.world.take_exit(f.player, "west_exit"));
    REQUIRE(f.entities.set_active(hall.value(), false));
    REQUIRE(f.world.take_exit(f.player, "east"));
    CHECK_FALSE(f.world.find_object("cave_chest"));
    REQUIRE(f.world.take_exit(f.player, "west_exit"));
    CHECK_FALSE(f.entities.find(hall.value())->active);

    f.world.close();
    CHECK(f.entities.size() == 1);
}

TEST_CASE("Invalid worlds are rejected", "[world]")
{
    Fixture f;
    const auto rejected = [&](const auto& change) {
        WorldData data = f.data;
        change(data);
        return !validate_world(data, f.registry);
    };
    REQUIRE(validate_world(f.data, f.registry));
    CHECK(rejected([](WorldData& d) { d.pieces[1].name = "hall"; }));
    CHECK(rejected([](WorldData& d) { d.pieces[1].piece_id = AssetId::generate().value(); }));
    CHECK(rejected([](WorldData& d) { d.pieces[1].position = {63, 0}; }));
    CHECK(rejected([](WorldData& d) {
        d.pieces[1].position.x = std::numeric_limits<std::int32_t>::max();
    }));
    CHECK(rejected([](WorldData& d) { d.connections[0].to_instance = "nowhere"; }));
    CHECK(rejected([](WorldData& d) { d.connections[0].exit_point = "west"; }));
    CHECK(rejected([](WorldData& d) { d.connections[0].entry_point = "east"; }));
    CHECK(rejected([](WorldData& d) { d.connections[1].name = "in"; }));
    CHECK(rejected([](WorldData& d) {
        d.connections.push_back({"twice", "hall", "east", "hall", "west"});
    }));
    CHECK(rejected([](WorldData& d) { d.locations[0].position = {64, 0}; }));
    CHECK(rejected([](WorldData& d) { d.objects[0].object = "absent"; }));
}

TEST_CASE("A failed transition changes nothing", "[world]")
{
    Fixture f;
    f.data.pieces.push_back({"broken", f.broken_id, {128, 0}});
    f.data.connections.push_back({"trap", "hall", "west_exit", "broken", "west"});
    REQUIRE(f.world.open(f.data, f.registry));
    CHECK_FALSE(f.world.take_exit(f.player, "east")); // Nothing loaded yet.
    REQUIRE(f.world.enter(f.player, "hall", "west"));
    const auto count = f.entities.size();

    CHECK_FALSE(f.world.take_exit(f.player, "west_exit"));
    CHECK_FALSE(f.world.enter(f.player, "cave", "absent"));
    CHECK_FALSE(f.world.enter(EntityId{999}, "cave", "west"));
    CHECK_FALSE(f.world.enter(f.world.find_object("hall_chest").value(), "cave", "west"));
    auto bad = f.data;
    bad.pieces[0].name = "";
    CHECK_FALSE(f.world.open(bad, f.registry));

    CHECK(f.world.current_instance() == "hall");
    CHECK(f.entities.size() == count);
    CHECK(f.transform(f.player).position == Vec2f{4.0F, 24.0F});
    CHECK(f.entities.find(f.world.find_object("hall_chest").value())->active);
}

TEST_CASE("Project validation checks map piece tiles", "[world]")
{
    Fixture f;
    CHECK(MapReferenceValidator{}.validate(f.registry).empty());

    const auto piece = std::dynamic_pointer_cast<const MapPieceDefinition>(
        f.registry.find(f.piece_id).value());
    REQUIRE(piece);
    auto metadata = piece->metadata();
    metadata.id = AssetId::generate().value();
    auto data = piece->data();
    data.map.tile_size = {8, 8};
    data.map.objects.clear();
    data.entry_points.clear();
    data.exit_points.clear();
    REQUIRE(f.registry.register_asset(std::make_shared<MapPieceDefinition>(metadata, data)));

    const auto report = MapReferenceValidator{}.validate(f.registry);
    CHECK_FALSE(report.empty());
}
