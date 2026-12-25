#pragma once

#include <retroforge/core/tile_definition.hpp>
#include <retroforge/engine/components.hpp>

#include <optional>
#include <string_view>

namespace retroforge::engine {

// One source for all tiles, so the tile a mover enters replaces the last one.
inline constexpr std::string_view tile_effect_source = "tile";

// How a tile definition maps to engine data. The tile's top left is the
// transform position. Each is empty when the tile does not need it.
[[nodiscard]] std::optional<ColliderComponent> tile_collider(const core::TileDefinition& tile);
[[nodiscard]] std::optional<MovementEffect> tile_movement_effect(
    const core::TileDefinition& tile);
[[nodiscard]] std::optional<MovementAreaComponent> tile_movement_area(
    const core::TileDefinition& tile);

} // namespace retroforge::engine
