#include <retroforge/editor/sprite_editing.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <limits>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/texture_definition.hpp>

namespace retroforge::editor {
namespace {

using core::ErrorCategory;
using Json = nlohmann::ordered_json;
using Size = core::Result<std::optional<core::Vec2i>>;

WriteReport refused(core::Error error, std::optional<core::AssetId> id = std::nullopt) {
    WriteReport report;
    report.id = id;
    report.diagnostics.add({core::ValidationSeverity::error, error.code, error.message, id,
                            "SpriteDefinition", "", ""});
    report.status = core::Result<void>::failure(std::move(error));
    return report;
}

struct Span {
    std::int64_t start, end;
};

// The cell holding a pixel along one axis.
std::optional<Span> cell_at(std::int64_t pixel, std::int64_t size, std::int64_t cell,
                            std::int64_t margin, std::int64_t spacing) {
    if (cell <= 0 || margin < 0 || spacing < 0 || pixel < margin) return std::nullopt;
    const auto offset = (pixel - margin) % (cell + spacing);
    const auto start = pixel - offset;
    if (offset >= cell || start + cell > size) return std::nullopt;
    return Span{start, start + cell};
}

std::int32_t clamp32(std::int64_t value) {
    return static_cast<std::int32_t>(std::clamp<std::int64_t>(value,
        std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()));
}

// Whether the source rectangle lies inside the texture's image, when it has one.
core::Result<void> check_source(
    const AssetOperations& operations, core::AssetId texture, const core::RectI& source) {
    const auto size = texture_size(operations, texture);
    if (!size) return core::Result<void>::failure(size.error());
    if (!size.value() || source == core::RectI{}) return core::Result<void>::success();
    if (std::int64_t{source.x} + source.width > size.value()->x ||
        std::int64_t{source.y} + source.height > size.value()->y)
        return core::Result<void>::failure({ErrorCategory::invalid_argument,
            "sprite_source_outside_image", "The sprite source leaves the texture image."});
    return core::Result<void>::success();
}

} // namespace

std::optional<core::RectI> grid_region(
    const SpriteGrid& grid, core::Vec2i image_size, core::Vec2i first, core::Vec2i last) noexcept {
    const auto x = [&](std::int32_t pixel) {
        return cell_at(pixel, image_size.x, grid.cell.x, grid.margin.x, grid.spacing.x);
    };
    const auto y = [&](std::int32_t pixel) {
        return cell_at(pixel, image_size.y, grid.cell.y, grid.margin.y, grid.spacing.y);
    };
    const auto left = x(std::min(first.x, last.x)), right = x(std::max(first.x, last.x));
    const auto top = y(std::min(first.y, last.y)), bottom = y(std::max(first.y, last.y));
    if (!left || !right || !top || !bottom) return std::nullopt;
    return core::RectI{clamp32(left->start), clamp32(top->start),
        clamp32(right->end - left->start), clamp32(bottom->end - top->start)};
}

core::Vec2i PixelView::to_screen(core::Vec2i image) const noexcept {
    const std::int64_t scale = std::max(zoom, 1);
    return {clamp32(pan.x + image.x * scale), clamp32(pan.y + image.y * scale)};
}

core::Vec2i PixelView::to_image(core::Vec2i screen) const noexcept {
    const std::int64_t scale = std::max(zoom, 1);
    // Rounds down, so positions left of or above the image are negative.
    const auto divide = [scale](std::int64_t value) {
        return clamp32(value >= 0 ? value / scale : -((-value + scale - 1) / scale));
    };
    return {divide(std::int64_t{screen.x} - pan.x), divide(std::int64_t{screen.y} - pan.y)};
}

Size texture_size(const AssetOperations& operations, core::AssetId texture) {
    const auto info = operations.read(texture);
    if (!info) return Size::failure(info.error());
    const auto decoded = decode_asset(info.value().document);
    if (!decoded) return Size::failure(decoded.error());
    const auto* definition =
        dynamic_cast<const core::TextureDefinition*>(decoded.value().get());
    if (!definition)
        return Size::failure({ErrorCategory::invalid_argument, "not_a_texture",
                              "The sprite's texture dependency is not a texture asset."});
    if (definition->data().file.empty()) return Size::success(std::nullopt);

    const auto unreadable = [] {
        return Size::failure({ErrorCategory::io, "texture_unreadable",
                              "The texture image is not a readable PNG inside the project."});
    };
    const auto relative = from_utf8(definition->data().file);
    if (!core::FileSystem::resolve_project_path(operations.project_root(), relative))
        return unreadable();
    // Signature, IHDR length and type, then big-endian width and height.
    std::array<unsigned char, 24> header{};
    std::ifstream file(operations.project_root() / relative, std::ios::binary);
    file.read(reinterpret_cast<char*>(header.data()), header.size());
    const auto text = std::string_view(reinterpret_cast<const char*>(header.data()), header.size());
    if (!file || !text.starts_with("\x89PNG\r\n\x1a\n") || text.substr(12, 4) != "IHDR")
        return unreadable();
    const auto number = [&](std::size_t at) {
        return (std::uint32_t{header[at]} << 24) | (std::uint32_t{header[at + 1]} << 16) |
               (std::uint32_t{header[at + 2]} << 8) | std::uint32_t{header[at + 3]};
    };
    const auto width = number(16), height = number(20);
    constexpr std::uint32_t limit = std::numeric_limits<std::int32_t>::max();
    if (width == 0 || height == 0 || width > limit || height > limit) return unreadable();
    return Size::success(core::Vec2i{static_cast<std::int32_t>(width),
                                     static_cast<std::int32_t>(height)});
}

WriteReport create_sprite(AssetOperations& operations, std::string_view relative_path,
    std::string_view display_name, core::AssetId texture, const core::SpriteData& data) {
    if (const auto fits = check_source(operations, texture, data.source); !fits)
        return refused(fits.error());
    const auto id = core::AssetId::generate();
    if (!id) return refused(id.error());
    core::AssetMetadata metadata;
    metadata.id = id.value();
    metadata.kind = core::AssetKind::sprite;
    metadata.display_name = std::string(display_name);
    metadata.dependencies = {{texture, std::string(core::sprite_texture_role)}};
    const auto document = core::JsonSpriteDefinitionCodec{}.serialize(
        core::SpriteDefinition(metadata, data));
    if (!document) return refused(document.error());
    return operations.create(relative_path, document.value());
}

WriteReport update_sprite(
    AssetOperations& operations, core::AssetId id, const core::SpriteData& data) {
    const auto info = operations.read(id);
    if (!info) return refused(info.error(), id);
    const auto decoded = decode_asset(info.value().document);
    if (!decoded) return refused(decoded.error(), id);
    const auto* sprite = dynamic_cast<const core::SpriteDefinition*>(decoded.value().get());
    if (!sprite)
        return refused({ErrorCategory::invalid_argument, "not_a_sprite",
                        "The asset is not a sprite."}, id);
    const auto texture = sprite->texture_id();
    if (!texture) return refused(texture.error(), id);
    if (const auto fits = check_source(operations, texture.value(), data.source); !fits)
        return refused(fits.error(), id);

    // The codec writes the new object; it is then placed in the existing document.
    const auto written = core::JsonSpriteDefinitionCodec{}.serialize(
        core::SpriteDefinition(sprite->metadata(), data));
    if (!written) return refused(written.error(), id);
    Json document = Json::parse(info.value().document);
    document["asset"]["sprite"] = Json::parse(written.value())["asset"]["sprite"];
    return operations.update(id, document.dump(2));
}

} // namespace retroforge::editor
