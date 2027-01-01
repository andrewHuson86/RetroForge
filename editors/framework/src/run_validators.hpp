#pragma once

// The one list of engine validators that the editor and asset operations run.

#include <vector>

#include <retroforge/editor/project.hpp>

namespace retroforge::editor {

// Findings carry the asset's relative path. Load problems are not included.
// root is the project directory that media files are looked up in.
[[nodiscard]] core::ValidationResult run_validators(
    const std::filesystem::path& root, const std::vector<AssetEntry>& assets, const core::ValidationProfile& profile);

} // namespace retroforge::editor
