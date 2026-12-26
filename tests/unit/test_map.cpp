#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/engine/map.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge;
using namespace retroforge::core;

namespace {

std::shared_ptr<const TileDefinition> tile(TileData data = {})
{
    AssetMetadata metadata;
    metadata.id = AssetId::generate().value();
    metadata.kind = AssetKind::tile;
    metadata.display_name = "Tile";
    metadata.dependencies = {{AssetId::generate().value(), "sprite"}};
    return std::make_shared<TileDefinition>(metadata, data);
}

std::shared_ptr<const TileDefinition> wall()
{
    TileData data;
    data.collision.shape = TileCollisionShape::solid;
    return tile(data);
}

std::shared_ptr<const TileDefinition> mud()
{
    TileData data;
    data.collision.shape = TileCollisionShape::trigger;
    data.movement.speed_scale = 0.5F;
    return tile(data);
}

// A 4 by 3 map with one collision layer holding the given cells.
MapDefinition map_of(const std::vector<std::shared_ptr<const TileDefinition>>& tiles,
                     std::vector<std::uint32_t> cells)
{
    AssetMetadata metadata;
    metadata.id = AssetId::generate().value();
    metadata.kind = AssetKind::map;
    metadata.display_name = "Map";
    for (const auto& entry : tiles) metadata.dependencies.push_back({entry->id(), "tile"});
    MapData data;
    data.size = {4, 3};
    data.layers = {{"terrain", TileLayer::ground, true, true, std::move(cells)}};
    return {metadata, data};
}

AssetRegistry registry_of(const std::vector<std::shared_ptr<const TileDefinition>>& tiles)
{
    AssetRegistry registry;
    for (const auto& entry : tiles) REQUIRE(registry.register_asset(entry));
    return registry;
}

struct World {
    engine::EntityManager entities;
    engine::ComponentManager components{entities};
    engine::CollisionSystem collisions{entities, components};
    engine::MovementSystem movement{entities, components, collisions};
    engine::Map map{entities, components, movement};

    World() { REQUIRE(engine::register_built_in_components(components)); }

    EntityId mover(Vec2f position)
    {
        const auto id = entities.create();
        engine::TransformComponent transform;
        transform.position = position;
        REQUIRE(components.attach<engine::TransformComponent>(id, transform));
        engine::ColliderComponent collider;
        collider.bounds = {{0, 0}, {8, 8}};
        REQUIRE(components.attach<engine::ColliderComponent>(id, collider));
        engine::MovementComponent moving;
        moving.speed = 100.0F;
        REQUIRE(components.attach<engine::MovementComponent>(id, moving));
        return id;
    }
};

} // namespace

TEST_CASE("Maps save and load every field", "[map]")
{
    const auto base = map_of({wall()}, {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1});
    auto metadata = base.metadata();
    MapData data = base.data();
    data.tile_size = {8, 12};
    const auto object = AssetId::generate().value();
    metadata.dependencies.push_back({object, "object"});
    data.layers.push_back({"sky", TileLayer::foreground, false, false,
                           std::vector<std::uint32_t>(12)});
    data.objects = {{"chest", object, {31, 35}}};
    data.properties = {{"music", "cave"}};
    const MapDefinition map{metadata, data};
    const JsonMapDefinitionCodec codec;

    const auto text = codec.serialize(map);
    REQUIRE(text);
    const auto loaded = codec.deserialize(text.value());
    REQUIRE(loaded);
    const auto* result = dynamic_cast<const MapDefinition*>(loaded.value().get());
    REQUIRE(result);
    CHECK(result->metadata() == map.metadata());
    CHECK(result->data() == map.data());

    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
             {"\"foreground\"", "\"sky\""}, {"\"x\": 31", "\"x\": 32"},
             {"\"y\": 12", "\"y\": 4294967296"}, {"\"cave\"", "7"},
             {"\"objects\"", "\"things\""}}) {
        std::string changed = text.value();
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        INFO(to);
        CHECK_FALSE(codec.deserialize(changed));
    }
}

TEST_CASE("Map data and tile references are validated", "[map]")
{
    const auto solid = wall();
    const auto good = map_of({solid}, std::vector<std::uint32_t>(12, 1));
    REQUIRE(good.validate());
    const auto rejects = [&](auto change) {
        MapData data = good.data();
        change(data);
        return !MapDefinition{good.metadata(), data}.validate();
    };
    CHECK(rejects([](MapData& d) { d.size = {0, 3}; }));
    CHECK(rejects([](MapData& d) { d.size = {1 << 20, 2}; }));
    CHECK(rejects([](MapData& d) { d.tile_size = {0, 16}; }));
    CHECK(rejects([](MapData& d) { d.layers[0].cells.pop_back(); }));
    CHECK(rejects([](MapData& d) { d.layers[0].cells[0] = 2; }));
    CHECK(rejects([](MapData& d) { d.layers.push_back(d.layers[0]); }));
    CHECK(rejects([](MapData& d) { d.objects = {{"a", AssetId::generate().value(), {}}}; }));

    MapData narrow = good.data();
    narrow.tile_size = {8, 8};
    AssetRegistry registry = registry_of({solid});
    REQUIRE(registry.register_asset(std::make_shared<MapDefinition>(good.metadata(), narrow)));
    const auto report = MapReferenceValidator{}.validate(registry);
    REQUIRE(report.size() == 1);
    CHECK(report.messages()[0].code == "project.map.tile_size_mismatch");
}

TEST_CASE("Collision layers block movers and merge adjoining tiles", "[map]")
{
    const auto solid = wall();
    const auto registry = registry_of({solid});
    World world;
    // Column 2 and 3 solid: one rectangle from x 32.
    const auto definition = map_of({solid}, {0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1});
    REQUIRE(world.map.load(definition, registry));
    CHECK(world.map.collider_count() == 1);
    CHECK(world.collisions.query_point({63, 47}).size() == 1);
    CHECK(world.collisions.query_point({31, 8}).empty());

    const auto id = world.mover({0, 4});
    world.components.find<engine::MovementComponent>(id)->command.direction = {1, 0};
    world.movement.step(std::chrono::seconds{1});
    CHECK(world.components.find<engine::TransformComponent>(id)->position.x == 24.0F);

    // A failed load keeps the old map.
    CHECK_FALSE(world.map.load(definition, AssetRegistry{}));
    CHECK(world.map.collider_count() == 1);
    world.map.unload();
    CHECK_FALSE(world.map.is_loaded());
    CHECK(world.entities.size() == 1);

    // Non-collision layers add nothing.
    MapData visual = definition.data();
    visual.layers[0].collision = false;
    REQUIRE(world.map.load({definition.metadata(), visual}, registry));
    CHECK(world.map.collider_count() == 0);
}

TEST_CASE("Fixed colliders give no events with each other", "[map]")
{
    const auto first = wall();
    const auto second = mud();
    const auto registry = registry_of({first, second});
    World world;
    auto base = map_of({first, second}, {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    MapData data = base.data();
    data.layers.push_back(data.layers[0]);
    data.layers[1].name = "over";
    data.layers[1].cells[0] = 2;
    REQUIRE(world.map.load({base.metadata(), data}, registry));
    CHECK(world.map.collider_count() == 2);
    CHECK(world.collisions.update().empty());
    world.mover({2, 2});
    CHECK(world.collisions.update().size() == 2);
}

TEST_CASE("Tile movement effects follow the mover and are removed", "[map]")
{
    const auto slow = mud();
    const auto registry = registry_of({slow});
    World world;
    REQUIRE(world.map.load(map_of({slow}, {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}), registry));
    const auto id = world.mover({4, 4});
    auto* transform = world.components.find<engine::TransformComponent>(id);
    const auto* movement = world.components.find<engine::MovementComponent>(id);

    world.map.apply_tile_effects();
    world.map.apply_tile_effects();
    REQUIRE(movement->effects.size() == 1);
    CHECK(movement->effects[0].speed_scale == 0.5F);
    transform->position = {20, 4};
    world.map.apply_tile_effects();
    CHECK(movement->effects.empty());

    transform->position = {4, 4};
    world.map.apply_tile_effects();
    REQUIRE(movement->effects.size() == 1);
    world.components.find<engine::MovementComponent>(id)->mode = engine::MovementMode::jumping;
    world.map.apply_tile_effects();
    CHECK(movement->effects.empty());

    world.components.find<engine::MovementComponent>(id)->mode = engine::MovementMode::walking;
    // In side view the tile under the feet counts, not the one at the center.
    engine::MovementSystem side{world.entities, world.components, world.collisions,
                                engine::MovementPerspective::side_view};
    engine::Map platform{world.entities, world.components, side};
    REQUIRE(platform.load(map_of({slow}, {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0}), registry));
    transform->position = {4, 8}; // Feet on the top edge of the second row.
    platform.apply_tile_effects();
    CHECK(movement->effects.size() == 1);
    platform.unload();

    transform->position = {4, 4};
    world.map.apply_tile_effects();
    REQUIRE(movement->effects.size() == 1);
    world.map.unload();
    CHECK(movement->effects.empty());
}

TEST_CASE("The sample map loads with its tiles", "[map]")
{
    const std::filesystem::path samples{RETROFORGE_SAMPLES_DIR};
    AssetRegistry registry;
    for (const auto& entry : std::filesystem::directory_iterator(samples / "tiles")) {
        if (!entry.path().filename().string().ends_with(".tile.json")) continue;
        const auto text = FileSystem::read_text_file(entry.path());
        REQUIRE(text);
        const auto asset = JsonTileDefinitionCodec{}.deserialize(text.value());
        REQUIRE(asset);
        REQUIRE(registry.register_asset(asset.value()));
    }
    const auto text = FileSystem::read_text_file(samples / "maps" / "meadow.map.json");
    REQUIRE(text);
    const auto asset = JsonMapDefinitionCodec{}.deserialize(text.value());
    REQUIRE(asset);
    REQUIRE(registry.register_asset(asset.value()));
    CHECK(MapReferenceValidator{}.validate(registry).empty());

    const auto map = std::dynamic_pointer_cast<const MapDefinition>(asset.value());
    REQUIRE(map);
    int visual = 0;
    int collision = 0;
    for (const auto& layer : map->data().layers) ++(layer.collision ? collision : visual);
    CHECK(visual >= 2);
    CHECK(collision >= 2);

    World world;
    REQUIRE(world.map.load(*map, registry));
    // Four walls, one pond and two ladder cells. Mud has no collision.
    CHECK(world.map.collider_count() == 7);
}

TEST_CASE("Map drawing keeps layer order and skips off-screen tiles", "[map]")
{
    REQUIRE(SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"));
    REQUIRE(SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software"));
    engine::WindowSystem window;
    REQUIRE(window.initialize({}));
    engine::PixelArtRenderer renderer;
    REQUIRE(renderer.initialize(window));
    const std::vector<std::uint8_t> pixels(16 * 16 * 4, 255);
    const auto texture = renderer.create_texture(16, 16, pixels);
    REQUIRE(texture);

    AssetMetadata metadata;
    metadata.id = AssetId::generate().value();
    metadata.kind = AssetKind::sprite;
    metadata.display_name = "Sprite";
    metadata.dependencies = {{AssetId::generate().value(), "texture"}};
    const SpriteDefinition sprite{metadata, {}};

    const auto front = tile();
    const auto back = tile();
    const auto registry = registry_of({front, back});
    const auto base = map_of({front, back}, std::vector<std::uint32_t>(12, 1));
    MapData data = base.data();
    // Listed first but in front by depth.
    data.layers[0].depth = TileLayer::foreground;
    data.layers.push_back({"back", TileLayer::background, true, false,
                           std::vector<std::uint32_t>(12, 2)});
    World world;
    REQUIRE(world.map.load({base.metadata(), data}, registry));

    std::vector<AssetId> asked;
    const engine::TileImageSource images = [&](const TileDefinition& wanted) {
        asked.push_back(wanted.id());
        return Result<engine::TileImage>::success({&sprite, {texture.value(), 16, 16}});
    };
    const auto draw = [&](RectI view) {
        REQUIRE(renderer.begin_frame());
        const auto count = world.map.draw(renderer, view, images);
        REQUIRE(count);
        REQUIRE(renderer.present());
        return count.value();
    };
    CHECK(draw({0, 0, 64, 48}) == 24);
    CHECK(asked == std::vector<AssetId>{back->id(), front->id()});
    CHECK(draw({16, 16, 16, 16}) == 2);
    CHECK(draw({15, 15, 2, 2}) == 8);
    CHECK(draw({-16, 0, 16, 16}) == 0);
    CHECK(draw({64, 48, 320, 180}) == 0);
    // At an origin the view is still in world pixels.
    REQUIRE(world.map.load({base.metadata(), data}, registry, {100, -48}));
    CHECK(draw({100, -48, 64, 48}) == 24);
    CHECK(draw({0, 0, 64, 48}) == 0);
}

TEST_CASE("A map loaded at an origin applies tile effects there", "[map]")
{
    const auto slow = mud();
    World world;
    const Vec2i origin{-64, 32};
    REQUIRE(world.map.load(map_of({slow}, {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}),
                           registry_of({slow}), origin));
    const auto id = world.entities.create();
    auto* transform = world.components.attach<engine::TransformComponent>(id).value();
    auto* mover = world.components.attach<engine::MovementComponent>(id).value();

    transform->position = {-56.0F, 40.0F};
    world.map.apply_tile_effects();
    CHECK(mover->effects.size() == 1);
    transform->position = {8.0F, 8.0F}; // The same cell of a map at {0, 0}.
    world.map.apply_tile_effects();
    CHECK(mover->effects.empty());
}
