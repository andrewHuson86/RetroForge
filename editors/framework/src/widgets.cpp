#include <retroforge/editor/widgets.hpp>

#include <algorithm>
#include <utility>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/texture_definition.hpp>
#include <retroforge/editor/asset_duplicates.hpp>

namespace retroforge::editor {
namespace {

using Json = nlohmann::ordered_json;
using Text = core::Result<std::string>;

Text fail(const char* code, std::string message) {
    return Text::failure({core::ErrorCategory::invalid_argument, code, std::move(message)});
}

} // namespace

std::vector<AssetChoice> asset_choices(
    const Project& project, std::optional<core::AssetKind> kind, std::string_view filter) {
    std::vector<AssetChoice> result;
    for (const auto index : project.filter(filter)) {
        const auto& entry = project.assets()[index];
        const auto& definition = *entry.definition;
        if (kind && definition.kind() != *kind) continue;
        result.push_back({definition.id(), definition.metadata().display_name +
            (entry.dirty() ? " *" : "") + "  [" + std::string(kind_label(definition.kind())) + "]",
            entry.relative_path});
    }
    return result;
}

std::vector<core::AssetKind> asset_kinds(const Project& project) {
    std::vector<core::AssetKind> kinds;
    for (const auto& entry : project.assets()) kinds.push_back(entry.definition->kind());
    std::sort(kinds.begin(), kinds.end());
    kinds.erase(std::unique(kinds.begin(), kinds.end()), kinds.end());
    return kinds;
}

std::vector<DuplicateGroup> duplicate_groups(const Project& project) {
    std::vector<AssetInfo> assets;
    for (const auto& entry : project.assets())
        assets.push_back({entry.definition->metadata(), entry.relative_path, entry.text, {}});
    std::vector<DuplicateGroup> result;
    for (auto& ids : find_duplicate_names(assets)) result.push_back({false, std::move(ids)});
    for (auto& ids : find_duplicate_content(assets)) result.push_back({true, std::move(ids)});
    return result;
}

std::vector<AssetChoice> duplicate_choices(const Project& project, const DuplicateGroup& group,
    std::optional<core::AssetKind> kind, std::string_view filter) {
    const auto contains = [&group](core::AssetId id) {
        return std::find(group.ids.begin(), group.ids.end(), id) != group.ids.end();
    };
    const auto matching = asset_choices(project, kind, filter);
    if (std::none_of(matching.begin(), matching.end(),
            [&](const AssetChoice& choice) { return contains(choice.id); }))
        return {};
    auto members = asset_choices(project);
    std::erase_if(members, [&](const AssetChoice& choice) { return !contains(choice.id); });
    return members;
}

Reference resolve_reference(
    const Project& project, core::AssetId id, std::optional<core::AssetKind> expected) {
    const auto* target = project.find(id);
    if (!target) return {id, "", "missing " + id.to_string(), ReferenceState::missing};
    const bool wrong = expected && target->definition->kind() != *expected;
    return {id, "", target->definition->metadata().display_name,
            wrong ? ReferenceState::wrong_kind : ReferenceState::resolved};
}

std::vector<Reference> reference_list(const Project& project, const AssetEntry& entry) {
    std::vector<Reference> result;
    for (const auto& dependency : entry.definition->metadata().dependencies) {
        auto reference = resolve_reference(project, dependency.asset_id);
        reference.role = dependency.role;
        result.push_back(std::move(reference));
    }
    return result;
}

std::vector<Reference> dependent_list(const Project& project, const AssetEntry& entry) {
    const auto id = entry.definition->id();
    std::vector<Reference> result;
    for (const auto& other : project.assets())
        for (const auto& dependency : other.definition->metadata().dependencies)
            if (dependency.asset_id == id) {
                result.push_back({other.definition->id(), dependency.role,
                    other.definition->metadata().display_name, ReferenceState::resolved});
                break;
            }
    return result;
}

std::string issue_text(const Project* project, const core::ValidationMessage& issue) {
    std::string where = issue.file_path;
    if (where.empty() && issue.asset_id && project)
        if (const auto* entry = project->find(*issue.asset_id)) where = entry->relative_path;
    const char* severity = issue.severity == core::ValidationSeverity::error ? "error"
        : issue.severity == core::ValidationSeverity::warning ? "warning" : "info";
    return std::string(severity) + "  " + where + "  " + issue.code + ": " + issue.message;
}

bool is_project_folder(std::string_view path) {
    std::error_code error;
    return !path.empty() && std::filesystem::is_regular_file(
        from_utf8(path) / from_utf8(project_file_name), error);
}

Text read_value(const AssetEntry& entry, std::string_view pointer) try {
    const auto document = Json::parse(entry.text);
    const Json::json_pointer at{std::string(pointer)};
    if (!document.contains(at)) return fail("value_not_found", "No value at " + std::string(pointer));
    return Text::success(document.at(at).dump());
} catch (const nlohmann::json::exception& exception) {
    return fail("invalid_value", exception.what());
}

Text with_value(const AssetEntry& entry, std::string_view pointer, std::string_view json_value) try {
    auto document = Json::parse(entry.text);
    const Json::json_pointer at{std::string(pointer)};
    // Only existing values: a codec may ignore a misspelt new member.
    if (!document.contains(at)) return fail("value_not_found", "No value at " + std::string(pointer));
    const auto value = Json::parse(json_value.begin(), json_value.end());
    if (document.at(at) == value) return Text::success(entry.text);
    document.at(at) = value;
    auto text = document.dump(2);
    if (!entry.text.empty() && entry.text.back() == '\n') text += '\n';
    const auto checked = decode_asset(text);
    if (!checked) return Text::failure(checked.error());
    return Text::success(std::move(text));
} catch (const nlohmann::json::exception& exception) {
    return fail("invalid_value", exception.what());
}

core::Result<core::Color> read_color(const AssetEntry& entry, std::string_view pointer) {
    using Read = core::Result<core::Color>;
    const auto text = read_value(entry, pointer);
    if (!text) return Read::failure(text.error());
    const auto json = Json::parse(text.value(), nullptr, false);
    std::array<std::uint8_t, 4> channels{};
    const char* names[] = {"red", "green", "blue", "alpha"};
    for (std::size_t i = 0; i < channels.size(); ++i) {
        const auto found = json.is_object() ? json.find(names[i]) : json.end();
        if (!json.is_object() || found == json.end() || !found->is_number_unsigned() ||
            found->get<std::uint64_t>() > 255)
            return Read::failure({core::ErrorCategory::invalid_argument, "not_a_color",
                                  "The value is not a color."});
        channels[i] = found->get<std::uint8_t>();
    }
    return Read::success({channels[0], channels[1], channels[2], channels[3]});
}

std::string color_value(core::Color color) {
    return Json{{"red", color.red}, {"green", color.green},
                {"blue", color.blue}, {"alpha", color.alpha}}.dump();
}

std::optional<SpriteLayout> sprite_layout(const Project& project, core::AssetId id) {
    const auto* entry = project.find(id);
    const auto* sprite = entry
        ? dynamic_cast<const core::SpriteDefinition*>(entry->definition.get()) : nullptr;
    if (!sprite) return std::nullopt;
    const auto& data = sprite->data();
    return SpriteLayout{data,
        static_cast<int>(data.display_size.x ? data.display_size.x : data.source.width),
        static_cast<int>(data.display_size.y ? data.display_size.y : data.source.height)};
}

core::Result<std::filesystem::path> preview_image_path(
    const Project& project, core::AssetId id) try {
    using Path = core::Result<std::filesystem::path>;
    const auto none = [](const char* code, std::string message) {
        return Path::failure({core::ErrorCategory::not_found, code, std::move(message)});
    };
    const auto* entry = project.find(id);
    if (entry) {
        if (const auto* sprite = dynamic_cast<const core::SpriteDefinition*>(entry->definition.get())) {
            const auto texture = sprite->texture_id();
            if (!texture) return Path::failure(texture.error());
            entry = project.find(texture.value());
        }
    }
    const auto* texture = entry
        ? dynamic_cast<const core::TextureDefinition*>(entry->definition.get()) : nullptr;
    if (!texture) return none("texture_not_found", "There is no texture to show.");
    const auto& file = texture->data().file;
    if (file.empty()) return none("image_not_set", "The texture names no image file.");
    if (const auto valid = texture->validate(); !valid) return Path::failure(valid.error());
    const auto relative = from_utf8(file);
    if (!core::FileSystem::resolve_project_path(project.root(), relative))
        return none("image_outside_project", "Image is outside the project: " + file);
    auto path = project.root() / relative;
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
        return none("image_not_found", "Image file not found: " + file);
    return Path::success(std::move(path));
} catch (const std::exception&) {
    return core::Result<std::filesystem::path>::failure(
        {core::ErrorCategory::io, "image_unreadable", "Image file not readable."});
}

std::optional<ImageRegion> image_region(
    const core::SpriteData& sprite, int image_width, int image_height) {
    if (image_width <= 0 || image_height <= 0) return std::nullopt;
    auto source = sprite.source;
    if (source == core::RectI{})
        source = {0, 0, image_width, image_height};
    // Subtractions, so that large values cannot overflow.
    if (source.x < 0 || source.y < 0 || source.width <= 0 || source.height <= 0 ||
        source.width > image_width - source.x || source.height > image_height - source.y)
        return std::nullopt;
    const auto w = static_cast<float>(image_width);
    const auto h = static_cast<float>(image_height);
    ImageRegion region{
        static_cast<float>(sprite.display_size.x ? sprite.display_size.x : source.width),
        static_cast<float>(sprite.display_size.y ? sprite.display_size.y : source.height),
        static_cast<float>(source.x) / w, static_cast<float>(source.y) / h,
        static_cast<float>(source.x + source.width) / w,
        static_cast<float>(source.y + source.height) / h};
    if (sprite.flip_horizontal) std::swap(region.u0, region.u1);
    if (sprite.flip_vertical) std::swap(region.v0, region.v1);
    return region;
}

} // namespace retroforge::editor
