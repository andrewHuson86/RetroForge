#include <retroforge/editor/widgets.hpp>

#include <nlohmann/json.hpp>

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

} // namespace retroforge::editor
