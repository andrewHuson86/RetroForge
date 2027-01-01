#include <retroforge/editor/history.hpp>

#include <utility>

namespace retroforge::editor {
namespace {
core::Result<void> nothing(const char* code) {
    return core::Result<void>::failure({core::ErrorCategory::invalid_argument, code, "There is nothing to do."});
}
} // namespace

core::Result<void> History::execute(Command command) {
    auto result = command.apply();
    if (!result) return result;
    commands_.erase(commands_.begin() + static_cast<std::ptrdiff_t>(position_), commands_.end());
    commands_.push_back(std::move(command));
    if (commands_.size() > limit_) commands_.erase(commands_.begin());
    position_ = commands_.size();
    return result;
}

core::Result<void> History::undo() {
    if (!can_undo()) return nothing("nothing_to_undo");
    auto result = commands_[position_ - 1].revert();
    if (result) --position_;
    return result;
}

core::Result<void> History::redo() {
    if (!can_redo()) return nothing("nothing_to_redo");
    auto result = commands_[position_].apply();
    if (result) ++position_;
    return result;
}

std::string History::undo_label() const { return can_undo() ? commands_[position_ - 1].label : ""; }
std::string History::redo_label() const { return can_redo() ? commands_[position_].label : ""; }

void History::clear() {
    commands_.clear();
    position_ = 0;
}

} // namespace retroforge::editor
