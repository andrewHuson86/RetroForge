#include <retroforge/engine/tile.hpp>

#include <string>

namespace retroforge::engine {

std::optional<ColliderComponent> tile_collider(const core::TileDefinition& tile) {
    const auto& collision = tile.data().collision;
    if (collision.shape == core::TileCollisionShape::none) return std::nullopt;
    core::RectI box = collision.bounds;
    if (box == core::RectI{}) box = {0, 0, tile.data().size.x, tile.data().size.y};
    ColliderComponent collider;
    collider.bounds = {{static_cast<float>(box.x), static_cast<float>(box.y)},
                       {static_cast<float>(box.x + box.width),
                        static_cast<float>(box.y + box.height)}};
    collider.solid = collision.shape == core::TileCollisionShape::solid;
    collider.layer = collision.layer;
    collider.mask = collision.mask;
    return collider;
}

std::optional<MovementEffect> tile_movement_effect(const core::TileDefinition& tile) {
    const auto& movement = tile.data().movement;
    if (movement.speed_scale == 1.0F && movement.blocked_capabilities == 0) return std::nullopt;
    return MovementEffect{std::string{tile_effect_source}, movement.speed_scale,
                          movement.blocked_capabilities, std::nullopt};
}

std::optional<MovementAreaComponent> tile_movement_area(const core::TileDefinition& tile) {
    const auto area = tile.data().movement.area;
    if (area == core::TileMovementArea::none) return std::nullopt;
    MovementAreaComponent component;
    component.mode = area == core::TileMovementArea::swimming ? MovementMode::swimming
                                                              : MovementMode::climbing;
    return component;
}

} // namespace retroforge::engine
