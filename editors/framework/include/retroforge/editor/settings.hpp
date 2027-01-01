#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <retroforge/core/result.hpp>

namespace retroforge::editor {

struct EditorSettings {
    std::vector<std::string> recent_projects; // UTF-8, newest first.
    float ui_scale{1.0f};                     // 0.75 to 3.
    bool show_browser{true};
    bool show_inspector{true};
    bool show_preview{true};
    bool show_log{true};
    bool show_errors{true};

    void add_recent(std::string_view path); // Keeps at most ten.

    friend bool operator==(const EditorSettings&, const EditorSettings&) = default;
};

// A missing file gives the defaults.
[[nodiscard]] core::Result<EditorSettings> load_settings(const std::filesystem::path& path);
[[nodiscard]] core::Result<void> save_settings(
    const std::filesystem::path& path, const EditorSettings& settings);

} // namespace retroforge::editor
