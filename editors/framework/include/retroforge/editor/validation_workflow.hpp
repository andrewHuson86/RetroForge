#pragma once

// Validates task outputs and drives revisions. See docs/ai/VALIDATION.md.

#include <functional>

#include <retroforge/editor/agent_tasks.hpp>
#include <retroforge/editor/asset_operations.hpp>

namespace retroforge::editor {

enum class CheckState { passed, warning, failed, skipped, unavailable };
enum class ValidationOutcome { passed, not_validated, failed };

[[nodiscard]] std::string_view check_state_name(CheckState state) noexcept;
[[nodiscard]] std::string_view validation_outcome_name(ValidationOutcome outcome) noexcept;

struct Finding {
    std::string id; // Stable across runs: check, code, asset, file and field.
    core::ValidationMessage diagnostic;
    std::string task_id; // Task that lists the asset or file; empty if none does.
    std::string agent;   // That task's assigned_agent.
};

struct CheckResult {
    std::string check;  // Such as "output", "project" or a declared kind.
    std::string target; // Output path or asset ID, or the declared target.
    CheckState state{CheckState::passed};
    std::string reason; // Why it was skipped or is unavailable.
    std::vector<Finding> findings;
};

struct ValidationReport {
    std::string project;
    std::string task_id;
    int revision{1};
    std::vector<CheckResult> checks;
    std::vector<std::string> downstream; // Tasks that depend on this one's work.
    // Finding IDs of the last recorded report that a check which ran no longer finds.
    std::vector<std::string> resolved;

    // failed if any check failed, else not_validated if any did not run.
    [[nodiscard]] ValidationOutcome outcome() const noexcept;
    // Format "retroforge.validation_report", version 1.
    [[nodiscard]] std::string to_json() const;
};

// A validator for a kind named in a task's "validation" list. It returns its
// findings; none means the check passed.
using TaskValidator = std::function<core::ValidationResult(
    const Task& task, const std::string& target, const AssetOperations& assets)>;

struct ValidationOptions {
    core::ValidationProfile profile = core::ValidationProfile::editor();
    std::map<std::string, TaskValidator> validators;
};

// Reloads assets, then checks the task. Changes nothing.
[[nodiscard]] core::Result<ValidationReport> validate_task(const TaskGraph& plan,
    std::string_view task_id, AssetOperations& assets, const ValidationOptions& options = {});

// validate_task, and records the report in the task's history.
[[nodiscard]] core::Result<ValidationReport> validate_and_record(TaskGraph& plan,
    std::string_view task_id, AssetOperations& assets, const ValidationOptions& options = {});

// Validates a task in review and, if this task caused a failure, returns it to
// ready with the findings named in the reason. Refused otherwise.
[[nodiscard]] core::Result<ValidationReport> request_revision(TaskGraph& plan,
    std::string_view task_id, AssetOperations& assets, const std::string& actor,
    const ValidationOptions& options = {});

// Validates a task in review and completes it. A failed report refuses; a
// not_validated one refuses unless accept_unvalidated is set.
[[nodiscard]] core::Result<ValidationReport> complete_task(TaskGraph& plan,
    std::string_view task_id, AssetOperations& assets, const std::string& actor,
    bool accept_unvalidated = false, const ValidationOptions& options = {});

struct Revalidation {
    std::vector<ValidationReport> reports; // Recorded; tasks in review or complete.
    std::vector<std::string> not_run;      // Affected tasks with nothing to check yet.
};

// Revalidates the tasks that produce or are affected by what changed. Statuses
// are left to the caller.
[[nodiscard]] core::Result<Revalidation> revalidate(TaskGraph& plan, const TaskChange& change,
    AssetOperations& assets, const ValidationOptions& options = {});

} // namespace retroforge::editor
