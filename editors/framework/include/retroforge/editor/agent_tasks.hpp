#pragma once

// Production task documents. See docs/ai/TASK_FORMAT.md.
// Task dependencies are task IDs; they are unrelated to asset dependencies.

#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <retroforge/core/identifiers.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::editor {

enum class TaskStatus { pending, ready, in_progress, blocked, review, complete, failed };

[[nodiscard]] std::string_view task_status_name(TaskStatus status) noexcept;
[[nodiscard]] bool task_transition_allowed(TaskStatus from, TaskStatus to) noexcept;

inline constexpr int default_max_attempts = 3;

struct TaskOutput {
    std::string type;
    std::string path; // Empty if not given.
    std::optional<core::AssetId> asset_id;
};

struct TaskEvidence {
    std::string criterion; // Exact text of an acceptance criterion.
    bool passed{};
    std::string reference; // Where the proof is, such as a report path.
};

struct Task {
    std::string id;
    std::string game_id;
    std::string type;
    std::string title;
    TaskStatus status{TaskStatus::pending};
    int priority{}; // Higher is ordered first.
    int attempts{};
    int max_attempts{default_max_attempts};
    int revision{1};
    std::vector<std::string> dependencies;
    std::vector<core::AssetId> input_assets;
    std::vector<TaskOutput> outputs;
    std::vector<std::string> acceptance_criteria;
    std::vector<TaskEvidence> evidence;
    std::string blocked_reason;
    std::string document; // The whole JSON document, with every field.
};

struct TaskParse {
    std::optional<Task> task; // Set only if there are no errors.
    core::ValidationResult diagnostics;
};

// Checks a version 1 document. source only labels diagnostics.
[[nodiscard]] TaskParse parse_task(std::string_view document, std::string_view source = {});

struct TaskSource {
    std::string name;
    std::string document;
};

struct TaskTransition {
    TaskStatus to{};
    std::string reason; // Needed to block, fail, request a revision or reopen.
    std::string actor;
    std::string blocked_by;
};

// What changed since work was done. inputs are compared with every string
// value in a task's "inputs", such as a file path.
struct TaskChange {
    std::vector<core::AssetId> assets;
    std::vector<std::string> inputs;
    std::vector<std::string> tasks;
};

struct TaskTrace {
    std::vector<std::string> producers; // Tasks with the asset in outputs.
    std::vector<std::string> consumers; // Tasks with the asset in input_assets.
};

// The tasks of one game plan, held in memory. Nothing is read or written.
class TaskGraph {
public:
    // The same sources in any order give the same graph and diagnostics.
    [[nodiscard]] static TaskGraph load(std::vector<TaskSource> sources);

    [[nodiscard]] const core::ValidationResult& diagnostics() const noexcept { return diagnostics_; }
    [[nodiscard]] const Task* find(std::string_view id) const;
    // Dependencies first, then higher priority, then ID. Tasks with a missing
    // or cyclic dependency, directly or not, are left out.
    [[nodiscard]] std::vector<std::string> order() const;
    // Why the task cannot be ready. Empty means it can.
    [[nodiscard]] std::vector<std::string> blockers(
        std::string_view id, const std::set<core::AssetId>& available_assets) const;

    // Changes the task in memory, including its document and history.
    [[nodiscard]] core::Result<void> transition(std::string_view id, const TaskTransition& change,
        const std::set<core::AssetId>& available_assets);
    // Records or replaces the result for one criterion, while in_progress or review.
    [[nodiscard]] core::Result<void> add_evidence(std::string_view id, const TaskEvidence& evidence);

    // Appends a validation record, a JSON object with a "validation" member, to
    // the task's history. Status and evidence are unchanged.
    [[nodiscard]] core::Result<void> record(std::string_view id, std::string_view entry);

    // Consumers of what changed and everything downstream of them, in order().
    [[nodiscard]] std::vector<std::string> affected_by(const TaskChange& change) const;
    [[nodiscard]] TaskTrace trace(core::AssetId id) const;

private:
    [[nodiscard]] bool in_cycle(const std::string& id) const;
    [[nodiscard]] std::set<std::string> upstream(const std::string& id) const;

    std::map<std::string, Task, std::less<>> tasks_;
    core::ValidationResult diagnostics_;
};

} // namespace retroforge::editor
