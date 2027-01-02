#pragma once

#include <optional>

#include <retroforge/core/logging.hpp>
#include <retroforge/editor/asset_operations.hpp>
#include <retroforge/editor/history.hpp>
#include <retroforge/editor/project.hpp>

namespace retroforge::editor {

struct LogEntry {
    core::LogLevel level;
    std::string message;
};

class Log final : public core::ILogger {
public:
    void write(core::LogLevel level, std::string_view message) override;
    [[nodiscard]] const std::vector<LogEntry>& entries() const { return entries_; }
    void clear() { entries_.clear(); }

private:
    std::vector<LogEntry> entries_;
};

// The open project, the selection and the undo history. Failures are logged.
// Commands refer to this object, so it cannot be copied or moved.
class Session {
public:
    Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // On failure the previous project stays open. Unsaved changes are
    // discarded on success, so ask first when dirty().
    [[nodiscard]] core::Result<void> open(const std::filesystem::path& root);
    void close();

    [[nodiscard]] const Project* project() const { return project_ ? &*project_ : nullptr; }
    [[nodiscard]] const AssetEntry* selected() const;
    void select(std::optional<core::AssetId> id);

    [[nodiscard]] core::Result<void> set_field(AssetField field, std::string_view value);
    // Replaces one value of the selected asset; see with_value() in widgets.hpp.
    [[nodiscard]] core::Result<void> set_value(std::string_view pointer, std::string_view json_value);
    [[nodiscard]] core::Result<void> undo();
    [[nodiscard]] core::Result<void> redo();
    [[nodiscard]] core::Result<void> save_all();
    [[nodiscard]] bool dirty() const;
    // Both change files at once through AssetOperations, cannot be undone and
    // clear the history. Both are refused while there are unsaved changes.
    // Imports a PNG as a new texture asset and selects it; see import_media().
    [[nodiscard]] core::Result<void> import_media(
        const std::filesystem::path& source, std::string_view relative_path);
    // Deletes an asset's document; see AssetOperations::remove(). Also refused
    // if the document changed on disk since the project read it.
    [[nodiscard]] core::Result<void> remove_asset(core::AssetId id);
    [[nodiscard]] const History& history() const { return history_; }
    [[nodiscard]] Log& log() { return log_; }

private:
    core::Result<void> report(core::Result<void> result);
    core::Result<void> ready_to_write();
    core::Result<void> finish_write(const WriteReport& written);

    std::optional<Project> project_;
    std::optional<core::AssetId> selection_;
    History history_;
    Log log_;
};

} // namespace retroforge::editor
