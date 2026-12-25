#include <retroforge/core/asset_dependency_resolver.hpp>
#include <retroforge/core/built_in_validators.hpp>
#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/core/tile_definition.hpp>
#include <retroforge/engine/tile.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <limits>
#include <memory>
#include <string>

using namespace retroforge;
using namespace retroforge::core;

namespace {

AssetMetadata metadata(const AssetId& sprite)
{
    AssetMetadata result;
    result.id = AssetId::generate().value();
    result.kind = AssetKind::tile;
    result.display_name = "Water";
    result.dependencies = {{sprite, "sprite"}};
    return result;
}

TileData water()
{
    TileData data;
    data.visual.tint = {10, 20, 30, 40};
    data.collision = {TileCollisionShape::trigger, {2, 4, 8, 6}, 2, 5};
    data.terrain = "water";
    data.movement = {0.5F, movement_capability::jump | movement_capability::run,
                     TileMovementArea::swimming};
    data.layer = TileLayer::decoration;
    data.interaction = TileInteraction{"fish", 4.0F};
    return data;
}

bool valid(const TileData& data)
{
    return static_cast<bool>(TileDefinition{metadata(AssetId::generate().value()), data}.validate());
}

} // namespace

TEST_CASE("Tile definitions save and load every field", "[tile]")
{
    const TileDefinition tile{metadata(AssetId::generate().value()), water()};
    const JsonTileDefinitionCodec codec;

    const auto text = codec.serialize(tile);
    REQUIRE(text);
    const auto loaded = codec.deserialize(text.value());
    REQUIRE(loaded);
    const auto* result = dynamic_cast<const TileDefinition*>(loaded.value().get());
    REQUIRE(result);
    CHECK(result->metadata() == tile.metadata());
    CHECK(result->data() == tile.data());
}

TEST_CASE("Tile visual and collision properties are independent", "[tile]")
{
    TileData wall;
    wall.visual.visible = false;
    wall.collision.shape = TileCollisionShape::solid;
    auto invisible = metadata(AssetId::generate().value());
    invisible.dependencies.clear();
    CHECK(TileDefinition{invisible, wall}.validate());
    CHECK(valid(TileData{})); // Drawn, with no collision.

    wall.visual.visible = true;
    CHECK_FALSE(TileDefinition{invisible, wall}.validate());
}

TEST_CASE("Tile properties are validated", "[tile]")
{
    const auto rejects = [](auto change) {
        TileData data = water();
        change(data);
        return !valid(data);
    };
    REQUIRE(valid(water()));
    CHECK(rejects([](TileData& d) { d.size = {0, 16}; }));
    CHECK(rejects([](TileData& d) { d.collision.bounds = {9, 0, 8, 8}; }));
    CHECK(rejects([](TileData& d) { d.collision.bounds = {0, -1, 8, 8}; }));
    CHECK(rejects([](TileData& d) { d.collision.bounds = {0, 0, 8, 0}; }));
    CHECK(rejects([](TileData& d) {
        d.collision.bounds = {1, 0, std::numeric_limits<std::int32_t>::max(), 8};
    }));
    CHECK(rejects([](TileData& d) { d.collision.layer = 0; }));
    CHECK(rejects([](TileData& d) { d.collision.mask = 0; }));
    CHECK(rejects([](TileData& d) { d.collision.shape = TileCollisionShape::none; }));
    CHECK(rejects([](TileData& d) { d.collision.shape = TileCollisionShape::solid; }));
    CHECK(rejects([](TileData& d) { d.terrain = "  "; }));
    CHECK(rejects([](TileData& d) { d.movement.speed_scale = -1.0F; }));
    CHECK(rejects([](TileData& d) {
        d.movement.speed_scale = std::numeric_limits<float>::quiet_NaN();
    }));
    CHECK(rejects([](TileData& d) { d.movement.blocked_capabilities = 1U << 9; }));
    CHECK(rejects([](TileData& d) { d.interaction->action.clear(); }));
    CHECK(rejects([](TileData& d) { d.interaction->range = -1.0F; }));

    TileData broken = water();
    broken.size = {0, 0};
    const auto report = TileDefinitionValidator{}.validate(
        TileDefinition{metadata(AssetId::generate().value()), broken});
    REQUIRE(report.size() == 1);
    CHECK(report.messages()[0].code == "asset.tile.invalid_tile_size");
}

TEST_CASE("The tile codec rejects bad documents", "[tile]")
{
    const JsonTileDefinitionCodec codec;
    const auto text =
        codec.serialize(TileDefinition{metadata(AssetId::generate().value()), water()});
    REQUIRE(text);
    const auto with = [&](const std::string& from, const std::string& to) {
        std::string changed = text.value();
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        return static_cast<bool>(codec.deserialize(changed));
    };
    CHECK_FALSE(with("\"tile\": {", "\"other\": {"));
    CHECK_FALSE(with("\"trigger\"", "\"round\""));
    CHECK_FALSE(with("\"swimming\"", "\"flying\""));
    CHECK_FALSE(with("\"jump\"", "\"teleport\""));
    CHECK_FALSE(with("\"red\": 10", "\"red\": 256"));
    CHECK_FALSE(with("\"mask\": 5", "\"mask\": -1"));
    CHECK_FALSE(with("\"speed_scale\": 0.5", "\"speed_scale\": 1e100"));
    CHECK_FALSE(with("\"action\"", "\"verb\""));
}

TEST_CASE("Missing and wrong-kind tile sprites are detected", "[tile]")
{
    const auto missing = AssetId::generate().value();
    AssetRegistry registry;
    REQUIRE(registry.register_asset(std::make_shared<TileDefinition>(metadata(missing), TileData{})));
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE(resolution.missing_dependencies.size() == 1);
    CHECK(resolution.missing_dependencies[0].target_asset_id == missing);
    CHECK(AssetDependencyGraphValidator{}.validate(registry).has_errors());
    CHECK(TileReferenceValidator{}.validate(registry).empty());

    auto other = metadata(AssetId::generate().value());
    other.dependencies.clear();
    TileData hidden;
    hidden.visual.visible = false;
    const auto not_sprite = std::make_shared<TileDefinition>(other, hidden);
    REQUIRE(registry.register_asset(not_sprite));
    REQUIRE(registry.register_asset(
        std::make_shared<TileDefinition>(metadata(not_sprite->id()), TileData{})));
    const auto report = TileReferenceValidator{}.validate(registry);
    REQUIRE(report.size() == 1);
    CHECK(report.messages()[0].code == "project.tile.not_a_sprite");
}

TEST_CASE("Tile definitions map to engine components", "[tile]")
{
    const TileDefinition tile{metadata(AssetId::generate().value()), water()};
    const auto collider = engine::tile_collider(tile);
    REQUIRE(collider);
    CHECK_FALSE(collider->solid);
    CHECK(collider->bounds == BoundingBox{{2.0F, 4.0F}, {10.0F, 10.0F}});
    CHECK(collider->layer == 2);
    CHECK(collider->mask == 5);
    const auto effect = engine::tile_movement_effect(tile);
    REQUIRE(effect);
    CHECK(effect->source == engine::tile_effect_source);
    CHECK(effect->speed_scale == 0.5F);
    CHECK(effect->blocked_capabilities == water().movement.blocked_capabilities);
    CHECK_FALSE(effect->remaining);
    const auto area = engine::tile_movement_area(tile);
    REQUIRE(area);
    CHECK(area->mode == engine::MovementMode::swimming);

    const TileDefinition plain{metadata(AssetId::generate().value()), TileData{}};
    CHECK_FALSE(engine::tile_collider(plain));
    CHECK_FALSE(engine::tile_movement_effect(plain));
    CHECK_FALSE(engine::tile_movement_area(plain));

    TileData solid;
    solid.collision.shape = TileCollisionShape::solid;
    const auto full =
        engine::tile_collider(TileDefinition{metadata(AssetId::generate().value()), solid});
    REQUIRE(full);
    CHECK(full->solid);
    CHECK(full->bounds == BoundingBox{{0.0F, 0.0F}, {16.0F, 16.0F}});
}

TEST_CASE("Sample tile assets load and resolve", "[tile]")
{
    const JsonAssetDefinitionCodec textures{AssetKind::texture};
    const JsonSpriteDefinitionCodec sprites;
    const JsonTileDefinitionCodec tiles;
    AssetRegistry registry;
    int tile_count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(
             std::filesystem::path{RETROFORGE_SAMPLES_DIR} / "tiles")) {
        const auto name = entry.path().filename().string();
        INFO(name);
        const auto text = FileSystem::read_text_file(entry.path());
        REQUIRE(text);
        const IAssetDefinitionCodec* codec = &textures;
        if (name.ends_with(".sprite.json")) codec = &sprites;
        if (name.ends_with(".tile.json")) {
            codec = &tiles;
            ++tile_count;
        }
        const auto asset = codec->deserialize(text.value());
        REQUIRE(asset);
        REQUIRE(registry.register_asset(asset.value()));
    }
    CHECK(tile_count == 6);
    CHECK(AssetDependencyResolver::resolve(registry).is_resolved());
    CHECK(TileReferenceValidator{}.validate(registry).empty());
}
