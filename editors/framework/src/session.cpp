#include <retroforge/editor/session.hpp>

#include <utility>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/editor/widgets.hpp>

namespace retroforge::editor {
namespace {
core::Result<void> missing(const char* code, const char* message) {
    return core::Result<void>::failure({core::ErrorCategory::not_found, code, message});
}
} // namespace

void Log::write(core::LogLevel level, std::string_view message) {
    if (entries_.size() >= 1000) entries_.erase(entries_.begin());
    entries_.push_back({level, std::string(message)});
}

core::Result<void> Session::report(core::Result<void> result) {
    if (!result) log_.write(core::LogLevel::error, result.error().code + ": " + result.error().message);
    return result;
}

core::Result<void> Session::open(const std::filesystem::path& root) {
    auto opened = Project::open(root);
    if (!opened) return report(core::Result<void>::failure(opened.error()));
    close();
    project_ = std::move(opened).value();
    log_.write(core::LogLevel::info, "Opened " + project_->name() + " (" +
        std::to_string(project_->assets().size()) + " assets)");
    return core::Result<void>::success();
}

void Session::close() {
    history_.clear();
    selection_.reset();
    project_.reset();
}

const AssetEntry* Session::selected() const {
    return project_ && selection_ ? project_->find(*selection_) : nullptr;
}

void Session::select(std::optional<core::AssetId> id) {
    selection_ = id && project_ && project_->find(*id) ? id : std::nullopt;
}

core::Result<void> Session::set_field(AssetField field, std::string_view value) {
    const auto* entry = selected();
    if (!entry) return report(missing("no_selection", "No asset is selected."));
    const auto id = entry->definition->id();
    auto after = project_->with_field(id, field, value);
    if (!after) return report(core::Result<void>::failure(after.error()));
    const auto& metadata = entry->definition->metadata();
    if (value == (field == AssetField::display_name ? metadata.display_name : metadata.description))
        return core::Result<void>::success();
    const std::string label = std::string(field == AssetField::display_name ? "Rename " : "Describe ") +
        metadata.display_name;
    return report(history_.execute({label,
        [this, id, text = std::move(after).value()] { return project_->replace_text(id, text); },
        [this, id, text = entry->text] { return project_->replace_text(id, text); }}));
}

core::Result<void> Session::set_value(std::string_view pointer, std::string_view json_value) {
    const auto* entry = selected();
    if (!entry) return report(missing("no_selection", "No asset is selected."));
    const auto id = entry->definition->id();
    auto after = with_value(*entry, pointer, json_value);
    if (!after) return report(core::Result<void>::failure(after.error()));
    if (after.value() == entry->text) return core::Result<void>::success();
    return report(history_.execute({"Edit " + entry->definition->metadata().display_name,
        [this, id, text = std::move(after).value()] { return project_->replace_text(id, text); },
        [this, id, text = entry->text] { return project_->replace_text(id, text); }}));
}

core::Result<void> Session::undo() { return report(history_.undo()); }
core::Result<void> Session::redo() { return report(history_.redo()); }

core::Result<void> Session::save_all() {
    if (!project_) return report(missing("no_project", "No project is open."));
    auto outcome = core::Result<void>::success();
    for (const auto& entry : project_->assets()) {
        if (!entry.dirty()) continue;
        auto saved = report(project_->save(entry.definition->id()));
        if (saved) log_.write(core::LogLevel::info, "Saved " + entry.relative_path);
        else outcome = saved;
    }
    return outcome;
}

core::Result<void> Session::ready_to_write() {
    if (!project_) return report(missing("no_project", "No project is open."));
    if (dirty())
        return report(core::Result<void>::failure({core::ErrorCategory::invalid_argument,
            "unsaved_changes", "Save the changes first."}));
    return core::Result<void>::success();
}

// Reads the project again, so the session shows what is now on disk.
core::Result<void> Session::finish_write(const WriteReport& written) {
    if (!written.status) {
        for (const auto& message : written.diagnostics.messages())
            if (message.severity == core::ValidationSeverity::error &&
                message.message != written.status.error().message)
                log_.write(core::LogLevel::error, message.code + ": " + message.message);
        return report(written.status);
    }
    history_.clear();
    auto reopened = Project::open(project_->root());
    if (!reopened) return report(core::Result<void>::failure(reopened.error()));
    project_ = std::move(reopened).value();
    select(selection_);
    return core::Result<void>::success();
}

core::Result<void> Session::import_media(
    const std::filesystem::path& source, std::string_view relative_path) {
    if (auto ready = ready_to_write(); !ready) return ready;
    auto operations = AssetOperations::open(project_->root());
    if (!operations) return report(core::Result<void>::failure(operations.error()));
    const auto written = operations.value().import_media(source, relative_path);
    if (auto done = finish_write(written); !done) return done;
    select(written.id);
    log_.write(core::LogLevel::info, "Imported " + std::string(relative_path));
    return core::Result<void>::success();
}

core::Result<void> Session::remove_asset(core::AssetId id) {
    if (auto ready = ready_to_write(); !ready) return ready;
    const auto* entry = project_->find(id);
    if (!entry) return report(missing("asset_not_found", "No such asset."));
    const auto on_disk = core::FileSystem::read_text_file(entry->path);
    if (!on_disk || on_disk.value() != entry->saved_text)
        return report(core::Result<void>::failure({core::ErrorCategory::io, "asset_changed_on_disk",
            "The file changed on disk; reopen the project first."}));
    const std::string path = entry->relative_path;
    auto operations = AssetOperations::open(project_->root());
    if (!operations) return report(core::Result<void>::failure(operations.error()));
    if (auto done = finish_write(operations.value().remove(id)); !done) return done;
    log_.write(core::LogLevel::info, "Removed " + path);
    return core::Result<void>::success();
}

bool Session::dirty() const {
    if (project_)
        for (const auto& entry : project_->assets())
            if (entry.dirty()) return true;
    return false;
}

} // namespace retroforge::editor
