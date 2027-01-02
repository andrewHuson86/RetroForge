#pragma once

// Display-free logic behind the shared editor widgets. Nothing here holds asset
// rules: values are written through Session::set_value and checked by the codecs.

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <retroforge/core/math.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/editor/project.hpp>

namespace retroforge::editor {

// Asset, event, character and item selection: pass the wanted kind.
struct AssetChoice {
    core::AssetId id;
    std::string label; // Name, "*" if unsaved, and kind.
    std::string relative_path;
};
[[nodiscard]] std::vector<AssetChoice> asset_choices(const Project& project,
    std::optional<core::AssetKind> kind = std::nullopt, std::string_view filter = {});

// The kinds the project holds, each once, in enumeration order.
[[nodiscard]] std::vector<core::AssetKind> asset_kinds(const Project& project);

// Likely duplicates, including unsaved edits; see asset_duplicates.hpp.
struct DuplicateGroup {
    bool same_content{}; // Otherwise the same kind and name.
    std::vector<core::AssetId> ids;
};
// Name groups first, then content groups. An asset can be in one of each.
[[nodiscard]] std::vector<DuplicateGroup> duplicate_groups(const Project& project);
// The group's members, or nothing if none passes the kind and text filters.
// A group is never shown in part.
[[nodiscard]] std::vector<AssetChoice> duplicate_choices(const Project& project,
    const DuplicateGroup& group, std::optional<core::AssetKind> kind = std::nullopt,
    std::string_view filter = {});

enum class ReferenceState { resolved, missing, wrong_kind };
struct Reference {
    core::AssetId id;
    std::string role;
    std::string label;
    ReferenceState state{ReferenceState::resolved};
};
[[nodiscard]] Reference resolve_reference(const Project& project, core::AssetId id,
    std::optional<core::AssetKind> expected = std::nullopt);
// The asset's dependencies, in document order.
[[nodiscard]] std::vector<Reference> reference_list(const Project& project, const AssetEntry& entry);
// The assets that depend directly on this one, in path order, including unsaved
// edits. Each has the dependent's ID and name, and the role it uses this one in.
[[nodiscard]] std::vector<Reference> dependent_list(const Project& project, const AssetEntry& entry);

// "error  path  code: message".
[[nodiscard]] std::string issue_text(const Project* project, const core::ValidationMessage& issue);

// File selection: whether the folder holds a project file.
[[nodiscard]] bool is_project_folder(std::string_view path);

// The value at a JSON pointer such as "/asset/tile/layer", as JSON text.
// Numeric and enumeration widgets read and write these.
[[nodiscard]] core::Result<std::string> read_value(const AssetEntry& entry, std::string_view pointer);
// The document with an existing value replaced; nothing is modified.
[[nodiscard]] core::Result<std::string> with_value(
    const AssetEntry& entry, std::string_view pointer, std::string_view json_value);

// Color selection, for {"red","green","blue","alpha"} objects.
[[nodiscard]] core::Result<core::Color> read_color(const AssetEntry& entry, std::string_view pointer);
[[nodiscard]] std::string color_value(core::Color color);

// Image preview: what a sprite looks like without its image file.
struct SpriteLayout {
    core::SpriteData data;
    int width{};  // 0 means the whole image, size unknown.
    int height{};
};
[[nodiscard]] std::optional<SpriteLayout> sprite_layout(const Project& project, core::AssetId id);

// The image file of a texture, or of the texture a sprite is cut from. Fails if
// there is none or it is missing or outside the project. It is not decoded.
[[nodiscard]] core::Result<std::filesystem::path> preview_image_path(
    const Project& project, core::AssetId id);

// The part of a decoded image a sprite shows, as texture coordinates.
struct ImageRegion {
    float width{};  // Display pixels.
    float height{};
    float u0{}, v0{}, u1{1}, v1{1}; // Swapped when flipped.
};
// Empty if the source rectangle does not fit the image.
[[nodiscard]] std::optional<ImageRegion> image_region(
    const core::SpriteData& sprite, int image_width, int image_height);

} // namespace retroforge::editor
