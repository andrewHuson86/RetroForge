#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include <retroforge/core/result.hpp>

namespace retroforge::editor {

struct Command {
    std::string label;
    std::function<core::Result<void>()> apply;
    std::function<core::Result<void>()> revert;
};

// Linear undo/redo. A command that fails leaves the history unchanged.
class History {
public:
    explicit History(std::size_t limit = 200) : limit_(limit) {}

    [[nodiscard]] core::Result<void> execute(Command command);
    [[nodiscard]] core::Result<void> undo();
    [[nodiscard]] core::Result<void> redo();
    [[nodiscard]] bool can_undo() const { return position_ > 0; }
    [[nodiscard]] bool can_redo() const { return position_ < commands_.size(); }
    [[nodiscard]] std::string undo_label() const;
    [[nodiscard]] std::string redo_label() const;
    void clear();

private:
    std::size_t limit_;
    std::size_t position_{};
    std::vector<Command> commands_;
};

} // namespace retroforge::editor
