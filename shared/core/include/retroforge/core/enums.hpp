#pragma once

#include <cstdint>

namespace retroforge::core {

enum class Axis : std::uint8_t {
    horizontal,
    vertical
};

enum class Direction2D : std::uint8_t {
    up,
    down,
    left,
    right
};

enum class AssetKind : std::uint8_t {
    unknown,
    texture,
    sprite,
    animation,
    map,
    entity_definition,
    item_definition,
    audio,
    tile
};

} // namespace retroforge::core
