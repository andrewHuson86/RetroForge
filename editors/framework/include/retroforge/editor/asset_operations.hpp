#pragma once

// Asset work without the editor UI. See docs/API_CONTRACTS.md "Asset operations".

#include <optional>
#include <span>

#include <retroforge/editor/project.hpp>

namespace retroforge::editor {

enum class AssetOperation { create, read, update, validate, query, remove, import_media, export_media };

struct OperationSupport {
    AssetOperation operation;
    std::string_view name;
    bool supported;
};

// Every operation, including the ones that report unsupported_operation.
[[nodiscard]] std::span<const OperationSupport> asset_operations() noexcept;

struct AssetInfo {
    core::AssetMetadata metadata;
    std::string relative_path; // UTF-8, '/' separated.
    std::string document;      // The whole asset document.
    std::vector<core::AssetId> dependents; // Assets that depend directly on this one.
};

// Every set criterion must match.
struct AssetQuery {
    std::optional<core::AssetKind> kind;
    std::string text; // In the name, kind or path; case-insensitive for ASCII.
    std::optional<core::AssetId> depends_on; // Direct dependency.
};

struct WriteReport {
    core::Result<void> status = core::Result<void>::success();
    // Findings about this asset, and any the change would add elsewhere.
    core::ValidationResult diagnostics;
    std::optional<core::AssetId> id; // Set once the document decodes.
};

// A snapshot of one project. Only create(), update(), remove() and
// import_media() change files.
class AssetOperations {
public:
    [[nodiscard]] static core::Result<AssetOperations> open(const std::filesystem::path& root);
    [[nodiscard]] const std::string& project_name() const { return project_.name(); }
    [[nodiscard]] const std::filesystem::path& project_root() const { return project_.root(); }
    // Takes a new snapshot. On failure the old one is kept.
    [[nodiscard]] core::Result<void> reload();

    [[nodiscard]] core::Result<AssetInfo> read(core::AssetId id) const;
    [[nodiscard]] std::vector<AssetInfo> query(const AssetQuery& query = {}) const;
    // Everything the asset depends on, directly or not, in load order.
    [[nodiscard]] core::Result<std::vector<core::AssetId>> required_assets(core::AssetId id) const;

    // Load problems, then the findings of every engine validator.
    [[nodiscard]] core::ValidationResult validate(
        const core::ValidationProfile& profile = core::ValidationProfile::editor()) const;
    [[nodiscard]] core::Result<core::ValidationResult> validate_asset(core::AssetId id) const;
    // What update() (known ID) or create() (new ID) would find. Writes nothing.
    [[nodiscard]] WriteReport check(std::string_view document) const;

    // relative_path names a new ".json" file inside the project.
    [[nodiscard]] WriteReport create(std::string_view relative_path, std::string document);
    // Replaces an asset's document. Its ID and kind cannot change.
    [[nodiscard]] WriteReport update(core::AssetId id, std::string document);

    // Copies a PNG to relative_path, a new ".png" path inside the project, and
    // creates a texture asset beside it (".texture.json") that names it.
    [[nodiscard]] WriteReport import_media(
        const std::filesystem::path& source, std::string_view relative_path);

    // Deletes an asset's document, not any image it names. Refused while another
    // asset depends on it.
    [[nodiscard]] WriteReport remove(core::AssetId id);

    // Not implemented: fails with unsupported_operation.
    [[nodiscard]] core::Result<void> export_media(
        core::AssetId id, const std::filesystem::path& destination) const;

private:
    explicit AssetOperations(Project project) : project_(std::move(project)) {}

    Project project_;
};

} // namespace retroforge::editor
