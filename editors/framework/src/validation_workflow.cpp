#include <retroforge/editor/validation_workflow.hpp>

#include <algorithm>
#include <exception>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>

namespace retroforge::editor {
namespace {

using core::AssetId;
using core::Error;
using core::ErrorCategory;
using core::ValidationMessage;
using core::ValidationResult;
using core::ValidationSeverity;
using Json = nlohmann::ordered_json;

template <typename T>
core::Result<T> refuse(const char* code, std::string message) {
    return core::Result<T>::failure(
        {ErrorCategory::invalid_argument, code, std::move(message)});
}

std::string normal(const std::string& path) {
    auto text = utf8(from_utf8(path).lexically_normal());
    while (!text.empty() && text.back() == '/') text.pop_back();
    return text;
}

// Whether file is the output path or lies below it.
bool covers(const std::string& output, const std::string& file) {
    if (output.empty() || file.empty()) return false;
    const auto root = normal(output);
    return root == "." || file == root || file.starts_with(root + "/");
}

bool lists(const Task& task, const ValidationMessage& message) {
    return std::any_of(task.outputs.begin(), task.outputs.end(), [&](const auto& output) {
        return (output.asset_id && output.asset_id == message.asset_id) ||
               covers(output.path, message.file_path);
    });
}

std::string agent_of(const Task& task) {
    const auto root = Json::parse(task.document);
    return root.value("assigned_agent", std::string{});
}

struct Builder {
    const TaskGraph& plan;
    const Task& task;
    ValidationReport& report;

    void add(std::string check, std::string target, const ValidationResult& found,
             bool own) {
        CheckResult result{std::move(check), std::move(target), CheckState::passed, {}, {}};
        for (const auto& message : found.messages()) {
            if (message.severity == ValidationSeverity::error) result.state = CheckState::failed;
            else if (message.severity == ValidationSeverity::warning &&
                     result.state == CheckState::passed)
                result.state = CheckState::warning;
            Finding finding{result.check + "|" + message.code + "|" +
                (message.asset_id ? message.asset_id->to_string() : std::string{}) + "|" +
                message.file_path + "|" + message.field_path, message, {}, {}};
            // The task under validation first, then any other producer.
            const Task* owner = own || lists(task, message) ? &task : nullptr;
            if (!owner)
                for (const auto& id : plan.order())
                    if (lists(*plan.find(id), message)) { owner = plan.find(id); break; }
            if (owner) {
                finding.task_id = owner->id;
                finding.agent = agent_of(*owner);
            }
            result.findings.push_back(std::move(finding));
        }
        report.checks.push_back(std::move(result));
    }

    void not_run(std::string check, std::string target, CheckState state, std::string reason) {
        report.checks.push_back(
            {std::move(check), std::move(target), state, std::move(reason), {}});
    }
};

ValidationResult problem(const char* code, std::string message, std::optional<AssetId> id,
                         std::string file, std::string field = {}) {
    ValidationResult result;
    result.add({ValidationSeverity::error, code, std::move(message), id, "task_output",
                std::move(field), std::move(file)});
    return result;
}

bool concerns(const ValidationMessage& message, AssetId id) {
    return message.asset_id == id || (message.code == "project.dependency.cycle" &&
        message.message.find(id.to_string()) != std::string::npos);
}

void check_output(Builder& build, const TaskOutput& output, std::size_t index,
                  const AssetOperations& assets, const std::filesystem::path& root,
                  const ValidationResult& project) {
    const auto field = "outputs[" + std::to_string(index) + "]";
    const auto path = output.path.empty() ? std::string{} : normal(output.path);
    const auto target = path.empty() ? output.asset_id->to_string() : path;
    const auto fail = [&](const char* code, std::string message, const char* member) {
        build.add("output", target,
                  problem(code, std::move(message), output.asset_id, path, field + member), true);
    };

    std::filesystem::path file;
    if (!path.empty()) {
        const auto inside = core::FileSystem::resolve_project_path(root, from_utf8(path));
        if (!inside)
            return fail("validation.output.outside_project", inside.error().message, ".path");
        file = root / from_utf8(path);
        std::error_code error;
        if (!std::filesystem::exists(file, error))
            return fail("validation.output.missing", "The output file does not exist.", ".path");
    }

    // The assets this output stands for.
    std::vector<AssetInfo> found;
    const auto all = assets.query();
    for (const auto& asset : all)
        if (output.asset_id ? asset.metadata.id == *output.asset_id
                            : covers(path, asset.relative_path))
            found.push_back(asset);
    if (output.asset_id && found.empty())
        return fail("validation.output.missing", "No loaded asset has this ID.", ".asset_id");
    const bool is_asset_path = path.ends_with(".json");
    if (output.asset_id && is_asset_path && found.front().relative_path != path)
        return fail("validation.output.mismatch", "The asset is not in this file.", ".path");

    ValidationResult result;
    for (const auto& message : project.messages())
        if (covers(path, message.file_path) ||
            std::any_of(found.begin(), found.end(),
                        [&](const auto& asset) { return concerns(message, asset.metadata.id); }))
            result.add(message);

    // Media files can only be shown to exist.
    std::error_code error;
    const bool media = !path.empty() && !is_asset_path &&
        std::filesystem::is_regular_file(file, error);
    if (media)
        build.not_run("output_content", target, CheckState::unavailable,
                      "No validator reads this file type.");
    if (found.empty() && result.empty()) {
        if (!media)
            build.not_run("output", target, CheckState::unavailable,
                          "No asset document was found to validate.");
        return;
    }
    build.add("output", target, result, true);
}

Json to_value(const ValidationReport& report) {
    Json counts{{"passed", 0}, {"warning", 0}, {"failed", 0}, {"skipped", 0}, {"unavailable", 0}};
    Json severities{{"info", 0}, {"warning", 0}, {"error", 0}};
    static constexpr const char* severity_names[] = {"info", "warning", "error"};
    auto checks = Json::array();
    for (const auto& check : report.checks) {
        const std::string state(check_state_name(check.state));
        counts[state] = counts[state].get<int>() + 1;
        Json item{{"check", check.check}, {"target", check.target}, {"state", state}};
        if (!check.reason.empty()) item["reason"] = check.reason;
        item["findings"] = Json::array();
        for (const auto& finding : check.findings) {
            const auto& message = finding.diagnostic;
            const std::string severity = severity_names[static_cast<int>(message.severity)];
            severities[severity] = severities[severity].get<int>() + 1;
            item["findings"].push_back({{"id", finding.id}, {"severity", severity},
                {"code", message.code}, {"message", message.message},
                {"asset_id", message.asset_id ? Json(message.asset_id->to_string()) : Json()},
                {"object_type", message.object_type}, {"file", message.file_path},
                {"field", message.field_path}, {"task_id", finding.task_id},
                {"agent", finding.agent}});
        }
        checks.push_back(std::move(item));
    }
    return {{"format", "retroforge.validation_report"}, {"format_version", 1},
            {"project", report.project}, {"task_id", report.task_id},
            {"revision", report.revision},
            {"outcome", validation_outcome_name(report.outcome())},
            {"check_counts", counts}, {"severity_counts", severities}, {"checks", checks},
            {"downstream", report.downstream}, {"resolved", report.resolved}};
}

// Findings of the latest recorded report that are gone, from checks that ran.
std::vector<std::string> resolved_since(const Task& task, const ValidationReport& now) {
    std::set<std::string> present;
    std::set<std::pair<std::string, std::string>> ran;
    for (const auto& check : now.checks) {
        if (check.state != CheckState::skipped && check.state != CheckState::unavailable)
            ran.emplace(check.check, check.target);
        for (const auto& finding : check.findings) present.insert(finding.id);
    }
    const auto root = Json::parse(task.document);
    std::vector<std::string> result;
    const auto history = root.value("history", Json::array());
    for (auto entry = history.rbegin(); entry != history.rend(); ++entry) {
        if (!entry->contains("validation")) continue;
        // History may have been edited by hand.
        try {
            for (const auto& check : entry->at("validation").at("checks")) {
                if (!ran.contains({check.at("check"), check.at("target")})) continue;
                for (const auto& finding : check.at("findings")) {
                    const auto id = finding.at("id").get<std::string>();
                    if (!present.contains(id)) result.push_back(id);
                }
            }
        } catch (const nlohmann::json::exception&) {
            result.clear();
        }
        break;
    }
    return result;
}

core::Result<void> record(TaskGraph& plan, const ValidationReport& report) {
    const Json entry{{"revision", report.revision}, {"validation", to_value(report)}};
    return plan.record(report.task_id,
                       entry.dump(-1, ' ', false, Json::error_handler_t::replace));
}

std::set<AssetId> available(const AssetOperations& assets) {
    std::set<AssetId> ids;
    for (const auto& asset : assets.query()) ids.insert(asset.metadata.id);
    return ids;
}

} // namespace

std::string_view check_state_name(CheckState state) noexcept {
    constexpr std::string_view names[] = {
        "passed", "warning", "failed", "skipped", "unavailable"};
    return names[static_cast<std::size_t>(state)];
}

std::string_view validation_outcome_name(ValidationOutcome outcome) noexcept {
    constexpr std::string_view names[] = {"passed", "not_validated", "failed"};
    return names[static_cast<std::size_t>(outcome)];
}

ValidationOutcome ValidationReport::outcome() const noexcept {
    auto result = checks.empty() ? ValidationOutcome::not_validated : ValidationOutcome::passed;
    for (const auto& check : checks) {
        if (check.state == CheckState::failed) return ValidationOutcome::failed;
        if (check.state == CheckState::skipped || check.state == CheckState::unavailable)
            result = ValidationOutcome::not_validated;
    }
    return result;
}

std::string ValidationReport::to_json() const {
    return to_value(*this).dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
}

core::Result<ValidationReport> validate_task(const TaskGraph& plan, std::string_view task_id,
    AssetOperations& assets, const ValidationOptions& options) try {
    using Report = core::Result<ValidationReport>;
    const auto* task = plan.find(task_id);
    if (!task) return refuse<ValidationReport>("task_not_found", "No such task.");
    if (const auto loaded = assets.reload(); !loaded) return Report::failure(loaded.error());

    ValidationReport report;
    report.project = assets.project_name();
    report.task_id = task->id;
    report.revision = task->revision;
    Builder build{plan, *task, report};

    build.add("task_document", task->id, parse_task(task->document, task->id).diagnostics, true);
    ValidationResult blocked;
    for (const auto& why : plan.blockers(task_id, available(assets)))
        blocked.add({ValidationSeverity::error, "validation.task.not_ready", why, std::nullopt,
                     "task", "dependencies", ""});
    build.add("task_dependencies", task->id, blocked, true);

    const auto project = assets.validate(options.profile);
    if (task->outputs.empty())
        build.not_run("output", "outputs", CheckState::skipped, "The task lists no outputs.");
    for (std::size_t i = 0; i < task->outputs.size(); ++i)
        check_output(build, task->outputs[i], i, assets, assets.project_root(), project);
    build.add("project", report.project, project, false);

    // Steps the task declares. schema and asset_references on "outputs" are
    // what the output checks above do.
    const auto root = Json::parse(task->document);
    for (const auto& step : root.value("validation", Json::array())) {
        const auto text = [&](const char* name) {
            return step.contains(name) && step[name].is_string()
                ? step[name].get<std::string>() : std::string{};
        };
        const auto kind = text("kind");
        const auto target = text("target");
        if (const auto found = options.validators.find(kind); found != options.validators.end()) {
            try {
                build.add(kind, target, found->second(*task, target, assets), true);
            } catch (const std::exception& exception) {
                build.not_run(kind, target, CheckState::unavailable,
                              std::string("The validator stopped: ") + exception.what());
            }
        } else if ((kind != "schema" && kind != "asset_references") || target != "outputs") {
            build.not_run(kind, target, CheckState::unavailable,
                          "No validator is implemented or registered for this step.");
        }
    }

    TaskChange change{{}, {}, {task->id}};
    for (const auto& output : task->outputs)
        if (output.asset_id) change.assets.push_back(*output.asset_id);
    report.downstream = plan.affected_by(change);
    std::erase(report.downstream, task->id);
    report.resolved = resolved_since(*task, report);
    return Report::success(std::move(report));
} catch (const std::exception& exception) {
    return core::Result<ValidationReport>::failure(
        {ErrorCategory::io, "validation_not_run", exception.what()});
}

core::Result<ValidationReport> validate_and_record(TaskGraph& plan, std::string_view task_id,
    AssetOperations& assets, const ValidationOptions& options) {
    auto report = validate_task(plan, task_id, assets, options);
    if (!report) return report;
    if (const auto saved = record(plan, report.value()); !saved)
        return core::Result<ValidationReport>::failure(saved.error());
    return report;
}

core::Result<ValidationReport> request_revision(TaskGraph& plan, std::string_view task_id,
    AssetOperations& assets, const std::string& actor, const ValidationOptions& options) {
    using Report = core::Result<ValidationReport>;
    const auto* task = plan.find(task_id);
    if (task && task->status != TaskStatus::review)
        return refuse<ValidationReport>("task_not_in_review", "The task is not in review.");
    auto report = validate_and_record(plan, task_id, assets, options);
    if (!report) return report;

    std::set<std::string> ids;
    for (const auto& check : report.value().checks)
        for (const auto& finding : check.findings)
            if (finding.task_id == task_id &&
                finding.diagnostic.severity == ValidationSeverity::error)
                ids.insert(finding.diagnostic.code + " [" + finding.id + "]");
    if (ids.empty())
        return refuse<ValidationReport>("validation_nothing_to_revise",
                                        "No error is attributed to this task.");
    std::string reason = "Fix only these findings:";
    for (const auto& id : ids) reason += " " + id;
    const auto moved = plan.transition(
        task_id, {TaskStatus::ready, reason, actor, {}}, available(assets));
    if (!moved) return Report::failure(moved.error());
    return report;
}

core::Result<ValidationReport> complete_task(TaskGraph& plan, std::string_view task_id,
    AssetOperations& assets, const std::string& actor, bool accept_unvalidated,
    const ValidationOptions& options) {
    using Report = core::Result<ValidationReport>;
    const auto* task = plan.find(task_id);
    if (task && task->status != TaskStatus::review)
        return refuse<ValidationReport>("task_not_in_review", "The task is not in review.");
    auto report = validate_and_record(plan, task_id, assets, options);
    if (!report) return report;
    const auto outcome = report.value().outcome();
    if (outcome == ValidationOutcome::failed)
        return refuse<ValidationReport>("validation_failed", "A validation check failed.");
    if (outcome == ValidationOutcome::not_validated && !accept_unvalidated)
        return refuse<ValidationReport>("validation_incomplete", "A check did not run.");
    const auto moved = plan.transition(
        task_id, {TaskStatus::complete, {}, actor, {}}, available(assets));
    if (!moved) return Report::failure(moved.error());
    return report;
}

core::Result<Revalidation> revalidate(TaskGraph& plan, const TaskChange& change,
    AssetOperations& assets, const ValidationOptions& options) {
    std::set<std::string> wanted;
    for (const auto& id : plan.affected_by(change)) wanted.insert(id);
    for (const auto& id : change.tasks)
        if (plan.find(id)) wanted.insert(id);
    for (const auto& asset : change.assets)
        for (const auto& id : plan.trace(asset).producers) wanted.insert(id);

    auto ordered = plan.order();
    for (const auto& id : wanted) // Unorderable tasks go last.
        if (std::find(ordered.begin(), ordered.end(), id) == ordered.end()) ordered.push_back(id);

    Revalidation result;
    for (const auto& id : ordered) {
        if (!wanted.contains(id)) continue;
        const auto status = plan.find(id)->status;
        if (status != TaskStatus::review && status != TaskStatus::complete) {
            result.not_run.push_back(id);
            continue;
        }
        auto report = validate_and_record(plan, id, assets, options);
        if (!report) return core::Result<Revalidation>::failure(report.error());
        result.reports.push_back(std::move(report).value());
    }
    return core::Result<Revalidation>::success(std::move(result));
}

} // namespace retroforge::editor
