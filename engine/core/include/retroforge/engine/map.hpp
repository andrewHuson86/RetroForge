#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/map_definition.hpp>
#include <retroforge/engine/movement.hpp>
#include <retroforge/engine/sprite.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace retroforge::engine {

// What draws one tile. A null sprite draws nothing.
struct TileImage {
    const core::SpriteDefinition* sprite{};
    TextureResource texture;
};
// Supplies the image of a visible tile. Called once per used tile per draw.
using TileImageSource = std::function<core::Result<TileImage>(const core::TileDefinition&)>;

// One loaded map, with its top left at the origin given to load.
//
// Collision layers become entities with fixed colliders, adjoining copies of a
// whole-tile collider merged into rectangles. The entities, components and
// movement system must outlive this. Not thread safe. Do not load or unload
// during an entity or component update.
class Map {
public:
    Map(EntityManager& entities, ComponentManager& components, MovementSystem& movement)
        : entities_(entities), components_(components), movement_(movement) {}
    ~Map() { unload(); }
    Map(const Map&) = delete;
    Map& operator=(const Map&) = delete;

    // Replaces any loaded map. Tiles come from the registry, which is not kept.
    // Needs the built-in component types. origin is in world pixels.
    // On failure nothing changes.
    [[nodiscard]] core::Result<void> load(const core::MapDefinition& map,
                                          const core::AssetRegistry& registry,
                                          core::Vec2i origin = {});
    // Destroys the collider entities and removes tile movement effects.
    void unload() noexcept;

    [[nodiscard]] bool is_loaded() const noexcept { return definition_ != nullptr; }
    [[nodiscard]] std::size_t collider_count() const noexcept { return colliders_.size(); }

    // Gives each active mover the effect of the tile it stands on, taken from
    // the topmost collision layer that has one, and removes it otherwise. Call
    // once per fixed step, before MovementSystem::step.
    void apply_tile_effects();

    // Queues the tiles that show in view (world pixels), drawn with view's top
    // left at the screen's, on render layer int(depth). Only cells near the
    // view are visited. Needs an open frame. Returns the number queued.
    [[nodiscard]] core::Result<std::size_t> draw(PixelArtRenderer& renderer, core::RectI view,
                                                 const TileImageSource& images) const;

private:
    // The tile in a layer's cell, or null if empty or outside the map.
    [[nodiscard]] const core::TileDefinition* tile_at(const core::MapLayer& layer,
                                                      core::Vec2f point) const noexcept;

    EntityManager& entities_;
    ComponentManager& components_;
    MovementSystem& movement_;
    std::unique_ptr<const core::MapDefinition> definition_;
    core::Vec2i origin_{};
    std::vector<std::shared_ptr<const core::TileDefinition>> tiles_;
    std::vector<std::size_t> order_; // Layer indices, back to front.
    std::vector<std::vector<std::size_t>> used_; // Tile indices used by each layer.
    std::vector<core::EntityId> colliders_;
};

} // namespace retroforge::engine
