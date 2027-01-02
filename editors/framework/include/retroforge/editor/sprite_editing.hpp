#pragma once

// Sprite editing without the editor UI. See docs/API_CONTRACTS.md "Sprite editing".

#include <optional>

#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/editor/asset_operations.hpp>

namespace retroforge::editor {

// A sprite sheet layout in image pixels.
struct SpriteGrid {
    core::Vec2i cell{16, 16};
    core::Vec2i margin{};  // Before the first cell.
    core::Vec2i spacing{}; // Between cells.
};

// The whole cells covering both pixels and everything between them. Empty when
// the grid is invalid, or either pixel is outside a cell that fits the image.
[[nodiscard]] std::optional<core::RectI> grid_region(
    const SpriteGrid& grid, core::Vec2i image_size, core::Vec2i first, core::Vec2i last) noexcept;

// An integer zoom, so every image pixel covers the same number of screen pixels.
struct PixelView {
    int zoom{1};       // Values below 1 act as 1.
    core::Vec2i pan{}; // Screen position of image pixel (0, 0).

    [[nodiscard]] core::Vec2i to_screen(core::Vec2i image) const noexcept;
    [[nodiscard]] core::Vec2i to_image(core::Vec2i screen) const noexcept;
};

// The pixel size of a texture asset's PNG, from its header. Empty when the
// texture names no image yet.
[[nodiscard]] core::Result<std::optional<core::Vec2i>> texture_size(
    const AssetOperations& operations, core::AssetId texture);

// Both write through AssetOperations and also refuse a source rectangle that
// leaves the texture's image. relative_path names a new ".json" file.
[[nodiscard]] WriteReport create_sprite(AssetOperations& operations,
    std::string_view relative_path, std::string_view display_name, core::AssetId texture,
    const core::SpriteData& data);
// Changes only the "sprite" object; the rest of the document is kept.
[[nodiscard]] WriteReport update_sprite(
    AssetOperations& operations, core::AssetId id, const core::SpriteData& data);

} // namespace retroforge::editor
