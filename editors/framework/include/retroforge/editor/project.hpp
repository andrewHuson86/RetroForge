#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::editor {

inline constexpr std::string_view project_file_name = "retroforge.project.json";

struct AssetEntry {
    std::filesystem::path path;
    std::string relative_path; // UTF-8, '/' separated.
    std::string text;          // Current document, including unsaved edits.
    std::string saved_text;    // Document as last read from or written to disk.
    std::shared_ptr<const core::AssetDefinition> definition; // From the shared codec.

    [[nodiscard]] bool dirty() const { return text != saved_text; }
};

enum class AssetField { display_name, description };

// Decodes a document with the shared codec that its "kind" names.
[[nodiscard]] core::Result<std::shared_ptr<const core::AssetDefinition>>
decode_asset(std::string_view text);

// A directory holding a project file, with every asset document below it.
class Project {
public:
    // Fails only if the project file is unusable. Bad assets become issues().
    [[nodiscard]] static core::Result<Project> open(const std::filesystem::path& root);

    [[nodiscard]] const std::string& name() const { return name_; }
    [[nodiscard]] const std::filesystem::path& root() const { return root_; }
    [[nodiscard]] const std::vector<AssetEntry>& assets() const { return assets_; }
    [[nodiscard]] const AssetEntry* find(core::AssetId id) const;
    // Indices into assets() whose name, kind or path contains the filter.
    [[nodiscard]] std::vector<std::size_t> filter(std::string_view text) const;
    // Load problems followed by metadata and dependency diagnostics.
    [[nodiscard]] core::ValidationResult issues() const;

    // Replaces a document in memory. It must decode to the same asset.
    [[nodiscard]] core::Result<void> replace_text(core::AssetId id, std::string text);
    // The document text with one field changed; nothing is modified.
    [[nodiscard]] core::Result<std::string> with_field(
        core::AssetId id, AssetField field, std::string_view value) const;
    // Adds a new asset in memory; save() creates its file. relative_path is
    // UTF-8 and names a ".json" file, inside the project, that does not exist.
    [[nodiscard]] core::Result<core::AssetId> add(std::string_view relative_path, std::string text);
    // Refuses to overwrite a file that changed on disk since it was read.
    [[nodiscard]] core::Result<void> save(core::AssetId id);
    // Deletes the asset's document file; other files stay. Refuses a file that
    // changed on disk since it was read. Dependents are not checked.
    [[nodiscard]] core::Result<void> remove(core::AssetId id);
    // Files that open() could not load.
    [[nodiscard]] const core::ValidationResult& load_issues() const { return load_issues_; }

private:
    AssetEntry* find_mutable(core::AssetId id);

    std::string name_;
    std::filesystem::path root_;
    std::vector<AssetEntry> assets_;
    core::ValidationResult load_issues_;
};

[[nodiscard]] std::string_view kind_label(core::AssetKind kind) noexcept;
[[nodiscard]] std::string utf8(const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path from_utf8(std::string_view text);

} // namespace retroforge::editor
