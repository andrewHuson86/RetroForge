#pragma once

#include <retroforge/core/result.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/engine/resource_manager.hpp>

namespace retroforge::engine {

// Builds the command that draws a sprite with its origin at position. The
// caller supplies the loaded texture for definition.texture_id(). Flipping
// mirrors the image, origin and offset about position.
[[nodiscard]] core::Result<SpriteDrawCommand> make_sprite_command(
    const core::SpriteDefinition& definition,
    const TextureResource& texture,
    core::Vec2i position,
    int layer = 0);

} // namespace retroforge::engine
