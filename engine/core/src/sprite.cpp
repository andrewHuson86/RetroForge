#include <retroforge/engine/sprite.hpp>

#include <cstdint>
#include <limits>

namespace retroforge::engine {
namespace {

core::Result<SpriteDrawCommand> failure(std::string code, std::string message)
{
    return core::Result<SpriteDrawCommand>::failure(
        {core::ErrorCategory::invalid_argument, std::move(code), std::move(message)});
}

// The top or left edge along one axis, widened so it cannot overflow.
std::int64_t edge(std::int64_t position, std::int64_t size,
                  std::int64_t origin, std::int64_t offset, bool flip) noexcept
{
    return flip ? position - (size - origin) - offset
                : position - origin + offset;
}

bool fits(std::int64_t value) noexcept
{
    return value >= std::numeric_limits<std::int32_t>::min() &&
           value <= std::numeric_limits<std::int32_t>::max();
}

} // namespace

core::Result<SpriteDrawCommand> make_sprite_command(
    const core::SpriteDefinition& definition,
    const TextureResource& texture,
    core::Vec2i position,
    int layer)
{
    if (const auto valid = definition.validate(); !valid) {
        return core::Result<SpriteDrawCommand>::failure(valid.error());
    }
    const core::SpriteData& data = definition.data();
    core::RectI source = data.source;
    if (source == core::RectI{}) {
        source = {0, 0, texture.width, texture.height};
    }
    if (!texture.texture.is_valid() || source.width <= 0 || source.height <= 0 ||
        std::int64_t{source.x} + source.width > texture.width ||
        std::int64_t{source.y} + source.height > texture.height) {
        return failure("sprite.source_out_of_bounds",
                       "The sprite source does not fit the supplied texture.");
    }

    const core::Vec2i size = data.display_size == core::Vec2i{}
        ? core::Vec2i{source.width, source.height}
        : data.display_size;
    const auto x = edge(position.x, size.x, data.origin.x, data.offset.x, data.flip_horizontal);
    const auto y = edge(position.y, size.y, data.origin.y, data.offset.y, data.flip_vertical);
    if (!fits(x) || !fits(y)) {
        return failure("sprite.position_out_of_range", "The sprite position is out of range.");
    }

    SpriteDrawCommand command;
    command.texture = texture.texture;
    command.source = source;
    command.destination = {static_cast<std::int32_t>(x), static_cast<std::int32_t>(y),
                           size.x, size.y};
    command.layer = layer;
    command.flip_horizontal = data.flip_horizontal;
    command.flip_vertical = data.flip_vertical;
    return core::Result<SpriteDrawCommand>::success(command);
}

} // namespace retroforge::engine
