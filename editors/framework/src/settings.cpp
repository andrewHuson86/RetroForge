#include <retroforge/editor/settings.hpp>

#include <algorithm>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>

namespace retroforge::editor {
namespace {
using Json = nlohmann::ordered_json;

template <typename Settings, typename Visit>
void flags(Settings& settings, Visit visit) {
    visit("show_browser", settings.show_browser);
    visit("show_inspector", settings.show_inspector);
    visit("show_preview", settings.show_preview);
    visit("show_log", settings.show_log);
    visit("show_errors", settings.show_errors);
}

core::Result<EditorSettings> invalid() {
    return core::Result<EditorSettings>::failure({core::ErrorCategory::serialization,
        "invalid_settings", "The editor settings file is not valid."});
}
} // namespace

void EditorSettings::add_recent(std::string_view path) {
    std::erase(recent_projects, path);
    recent_projects.emplace(recent_projects.begin(), path);
    if (recent_projects.size() > 10) recent_projects.resize(10);
}

core::Result<EditorSettings> load_settings(const std::filesystem::path& path) {
    const auto text = core::FileSystem::read_text_file(path);
    if (!text) {
        if (text.error().category == core::ErrorCategory::not_found)
            return core::Result<EditorSettings>::success({});
        return core::Result<EditorSettings>::failure(text.error());
    }
    try {
        const auto json = Json::parse(text.value());
        if (!json.is_object()) return invalid();
        EditorSettings settings;
        settings.recent_projects = json.value("recent_projects", settings.recent_projects);
        if (settings.recent_projects.size() > 10) settings.recent_projects.resize(10);
        settings.ui_scale = std::clamp(json.value("ui_scale", 1.0f), 0.75f, 3.0f);
        flags(settings, [&](const char* key, bool& value) { value = json.value(key, value); });
        return core::Result<EditorSettings>::success(std::move(settings));
    } catch (const nlohmann::json::exception&) {
        return invalid();
    }
}

core::Result<void> save_settings(const std::filesystem::path& path, const EditorSettings& settings) {
    Json json;
    json["recent_projects"] = settings.recent_projects;
    json["ui_scale"] = settings.ui_scale;
    flags(settings, [&](const char* key, const bool& value) { json[key] = value; });
    return core::FileSystem::atomic_write_text_file(
        path, json.dump(2, ' ', false, Json::error_handler_t::replace));
}

} // namespace retroforge::editor
