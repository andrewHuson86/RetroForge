#include <retroforge/editor/agent_tasks.hpp>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::editor {
namespace {

using core::AssetId;
using core::Error;
using core::ErrorCategory;
using core::ValidationSeverity;
using Json = nlohmann::ordered_json;

constexpr std::string_view status_names[] = {
    "pending", "ready", "in_progress", "blocked", "review", "complete", "failed"};
constexpr int max_number = 1'000'000'000;

void report(core::ValidationResult& out, std::string code, std::string message,
            std::string_view source, std::string field = {},
            ValidationSeverity severity = ValidationSeverity::error) {
    out.add({severity, std::move(code), std::move(message), std::nullopt, "task",
             std::move(field), std::string(source)});
}

// Reads fields of one document, reporting everything wrong with them.
struct Reader {
    core::ValidationResult& out;
    std::string_view source;

    void invalid(const std::string& path, const std::string& expected) {
        report(out, "task.field.invalid", path + " must be " + expected + ".", source, path);
    }

    const Json* member(const Json& object, const char* name, const std::string& prefix,
                       bool required) {
        const auto found = object.find(name);
        if (found != object.end()) return &*found;
        if (required)
            report(out, "task.field.missing", prefix + name + " is required.", source,
                   prefix + name);
        return nullptr;
    }

    std::string text_value(const Json& value, const std::string& path, bool may_be_empty = false) {
        if (value.is_string() && (may_be_empty || !value.get_ref<const std::string&>().empty()))
            return value.get<std::string>();
        invalid(path, may_be_empty ? "a string" : "a non-empty string");
        return {};
    }

    std::string text(const Json& object, const char* name, bool required = true,
                     const std::string& prefix = {}, bool may_be_empty = false) {
        const auto* value = member(object, name, prefix, required);
        return value ? text_value(*value, prefix + name, may_be_empty) : std::string{};
    }

    std::vector<std::string> strings(const Json& object, const char* name, bool required,
                                     bool unique, bool may_be_empty = false) {
        std::vector<std::string> result;
        const auto* value = member(object, name, {}, required);
        if (!value) return result;
        if (!value->is_array()) {
            invalid(name, "an array");
            return result;
        }
        std::set<std::string> seen;
        for (std::size_t i = 0; i < value->size(); ++i) {
            const auto path = std::string(name) + "[" + std::to_string(i) + "]";
            result.push_back(text_value((*value)[i], path, may_be_empty));
            if (unique && !seen.insert(result.back()).second) invalid(path, "unique");
        }
        return result;
    }

    int integer(const Json& object, const char* name, int minimum, int fallback) {
        const auto* value = member(object, name, {}, false);
        if (!value) return fallback;
        if (value->is_number()) {
            const double number = value->get<double>();
            if (number == std::floor(number) && number >= minimum && number <= max_number)
                return static_cast<int>(number);
        }
        invalid(name, "an integer from " + std::to_string(minimum) + " to " +
                          std::to_string(max_number));
        return fallback;
    }

    // Each element of an optional array that must hold objects.
    template <typename Visit>
    void objects(const Json& root, const char* name, bool required, Visit visit) {
        const auto* value = member(root, name, {}, required);
        if (!value) return;
        if (!value->is_array()) return invalid(name, "an array");
        for (std::size_t i = 0; i < value->size(); ++i) {
            const auto path = std::string(name) + "[" + std::to_string(i) + "]";
            if ((*value)[i].is_object()) visit((*value)[i], path + ".");
            else invalid(path, "an object");
        }
    }

    std::optional<AssetId> asset_id(const Json& value, const std::string& path) {
        if (value.is_string()) {
            const auto parsed = AssetId::parse(value.get_ref<const std::string&>());
            if (parsed) return parsed.value();
        }
        invalid(path, "an asset ID (UUID)");
        return std::nullopt;
    }
};

bool has_passed(const Task& task, const std::string& criterion) {
    return std::any_of(task.evidence.begin(), task.evidence.end(), [&](const auto& item) {
        return item.passed && item.criterion == criterion;
    });
}

bool fully_evidenced(const Task& task) {
    return std::all_of(task.acceptance_criteria.begin(), task.acceptance_criteria.end(),
                       [&](const auto& criterion) { return has_passed(task, criterion); });
}

core::Result<void> refuse(const char* code, std::string message) {
    return core::Result<void>::failure(
        {ErrorCategory::invalid_argument, code, std::move(message)});
}

bool holds_string(const Json& value, const std::set<std::string>& wanted) {
    if (value.is_string()) return wanted.contains(value.get<std::string>());
    if (!value.is_structured()) return false;
    for (const auto& child : value)
        if (holds_string(child, wanted)) return true;
    return false;
}

} // namespace

std::string_view task_status_name(TaskStatus status) noexcept {
    return status_names[static_cast<std::size_t>(status)];
}

bool task_transition_allowed(TaskStatus from, TaskStatus to) noexcept {
    using S = TaskStatus;
    switch (from) {
    case S::pending: return to == S::ready || to == S::blocked;
    case S::ready: return to == S::in_progress || to == S::blocked || to == S::pending;
    case S::in_progress: return to == S::review || to == S::blocked || to == S::failed;
    case S::blocked: return to == S::pending || to == S::failed;
    case S::review: return to == S::complete || to == S::ready || to == S::failed;
    case S::complete:
    case S::failed: return to == S::pending;
    }
    return false;
}

TaskParse parse_task(std::string_view document, std::string_view source) {
    TaskParse result;
    Reader read{result.diagnostics, source};

    // The JSON library keeps the last of two equal keys; reject them instead.
    std::vector<std::set<std::string>> keys;
    bool repeated = false;
    const auto root = Json::parse(document.begin(), document.end(),
        [&](int, Json::parse_event_t event, Json& parsed) {
            if (event == Json::parse_event_t::object_start) keys.emplace_back();
            else if (event == Json::parse_event_t::object_end) keys.pop_back();
            else if (event == Json::parse_event_t::key)
                repeated |= !keys.back().insert(parsed.get<std::string>()).second;
            return true;
        }, false);
    if (root.is_discarded() || !root.is_object() || repeated) {
        report(result.diagnostics, "task.json.invalid",
               "The document must be one JSON object without repeated keys.", source);
        return result;
    }

    static const std::set<std::string> known{
        "task_format", "task_format_version", "task_id", "game_id", "task_type", "title",
        "description", "status", "dependencies", "inputs", "input_assets", "outputs",
        "acceptance_criteria", "priority", "required_capabilities", "assigned_agent",
        "validation", "evidence", "assumptions", "blocked_reason", "blocked_by", "attempts",
        "max_attempts", "revision", "history"};
    for (const auto& item : root.items())
        if (!known.contains(item.key()))
            report(result.diagnostics, "task.field.unknown", item.key() + " is not a task field.",
                   source, item.key());

    Task task;
    task.document = std::string(document);
    if (read.text(root, "task_format") != "retroforge.task")
        read.invalid("task_format", "\"retroforge.task\"");
    const auto* version = read.member(root, "task_format_version", {}, true);
    if (version && *version != 1) read.invalid("task_format_version", "1");
    task.id = read.text(root, "task_id");
    task.game_id = read.text(root, "game_id", false);
    task.type = read.text(root, "task_type");
    task.title = read.text(root, "title");
    read.text(root, "description");

    const auto status = read.text(root, "status");
    const auto named = std::find(std::begin(status_names), std::end(status_names), status);
    if (named == std::end(status_names)) read.invalid("status", "a task status");
    else task.status = static_cast<TaskStatus>(named - std::begin(status_names));

    task.dependencies = read.strings(root, "dependencies", true, true);
    task.acceptance_criteria = read.strings(root, "acceptance_criteria", true, false);
    const auto criteria = root.find("acceptance_criteria");
    if (criteria != root.end() && criteria->is_array() && criteria->empty())
        read.invalid("acceptance_criteria", "a non-empty array");
    const auto* inputs = read.member(root, "inputs", {}, true);
    if (inputs && !inputs->is_object()) read.invalid("inputs", "an object");

    if (const auto* assets = read.member(root, "input_assets", {}, false)) {
        if (!assets->is_array()) read.invalid("input_assets", "an array");
        else
            for (std::size_t i = 0; i < assets->size(); ++i) {
                const auto id = read.asset_id((*assets)[i],
                                              "input_assets[" + std::to_string(i) + "]");
                if (!id) continue;
                if (std::find(task.input_assets.begin(), task.input_assets.end(), *id) !=
                    task.input_assets.end())
                    read.invalid("input_assets", "unique");
                task.input_assets.push_back(*id);
            }
    }

    read.objects(root, "outputs", true, [&](const Json& item, const std::string& prefix) {
        TaskOutput output;
        output.type = read.text(item, "type", true, prefix);
        output.path = read.text(item, "path", false, prefix);
        if (const auto* id = read.member(item, "asset_id", prefix, false))
            output.asset_id = read.asset_id(*id, prefix + "asset_id");
        read.text(item, "description", false, prefix, true);
        if (!item.contains("path") && !item.contains("asset_id"))
            read.invalid(prefix + "path", "given, or asset_id");
        task.outputs.push_back(std::move(output));
    });

    read.objects(root, "evidence", false, [&](const Json& item, const std::string& prefix) {
        TaskEvidence evidence;
        evidence.criterion = read.text(item, "criterion", true, prefix);
        evidence.reference = read.text(item, "reference", true, prefix);
        if (const auto* passed = read.member(item, "passed", prefix, true)) {
            if (passed->is_boolean()) evidence.passed = passed->get<bool>();
            else read.invalid(prefix + "passed", "a boolean");
        }
        for (const auto& field : item.items())
            if (field.key() != "criterion" && field.key() != "passed" &&
                field.key() != "reference")
                read.invalid(prefix + field.key(), "absent");
        task.evidence.push_back(std::move(evidence));
    });

    read.objects(root, "validation", false, [](const Json&, const std::string&) {});
    read.objects(root, "history", false, [](const Json&, const std::string&) {});
    read.strings(root, "required_capabilities", false, true);
    read.strings(root, "assumptions", false, false, true);
    read.strings(root, "blocked_by", false, false, true);
    read.text(root, "assigned_agent", false, {}, true);
    task.blocked_reason = read.text(root, "blocked_reason", false);
    task.priority = read.integer(root, "priority", 0, 0);
    task.attempts = read.integer(root, "attempts", 0, 0);
    task.max_attempts = read.integer(root, "max_attempts", 1, default_max_attempts);
    task.revision = read.integer(root, "revision", 1, 1);

    if (result.diagnostics.has_errors()) return result;

    if (task.attempts > task.max_attempts) read.invalid("attempts", "at most max_attempts");
    for (const auto& item : task.evidence)
        if (std::find(task.acceptance_criteria.begin(), task.acceptance_criteria.end(),
                      item.criterion) == task.acceptance_criteria.end())
            read.invalid("evidence", "about listed acceptance criteria");
    if (task.status == TaskStatus::blocked && task.blocked_reason.empty())
        report(result.diagnostics, "task.field.missing", "A blocked task needs blocked_reason.",
               source, "blocked_reason");
    if (task.status == TaskStatus::complete) {
        if (task.outputs.empty()) read.invalid("outputs", "non-empty for a complete task");
        if (!fully_evidenced(task))
            read.invalid("evidence", "passing for every criterion of a complete task");
    }
    if (!result.diagnostics.has_errors()) result.task = std::move(task);
    return result;
}

TaskGraph TaskGraph::load(std::vector<TaskSource> sources) {
    std::sort(sources.begin(), sources.end(), [](const auto& a, const auto& b) {
        return std::tie(a.name, a.document) < std::tie(b.name, b.document);
    });

    TaskGraph graph;
    std::map<std::string, std::string> names;
    std::set<std::string> duplicated;
    for (const auto& source : sources) {
        auto parsed = parse_task(source.document, source.name);
        graph.diagnostics_.append(parsed.diagnostics);
        if (!parsed.task) continue;
        const auto id = parsed.task->id;
        if (!names.emplace(id, source.name).second) {
            report(graph.diagnostics_, "task.id.duplicate", "Task ID " + id + " is used twice.",
                   source.name, "task_id");
            duplicated.insert(id);
            continue;
        }
        graph.tasks_.emplace(id, std::move(*parsed.task));
    }
    // Neither copy can be trusted to be the right one.
    for (const auto& id : duplicated) graph.tasks_.erase(id);

    std::set<std::string> games;
    for (const auto& [id, task] : graph.tasks_)
        if (!task.game_id.empty()) games.insert(task.game_id);
    if (games.size() > 1)
        report(graph.diagnostics_, "task.game.mixed", "Tasks name more than one game_id.", {},
               "game_id");

    for (const auto& [id, task] : graph.tasks_) {
        for (const auto& dependency : task.dependencies)
            if (!graph.tasks_.contains(dependency))
                report(graph.diagnostics_, "task.dependency.missing",
                       id + " depends on " + dependency + ", which is missing or invalid.",
                       names[id], "dependencies");
        if (graph.in_cycle(id))
            report(graph.diagnostics_, "task.dependency.cycle",
                   id + " is part of a dependency cycle.", names[id], "dependencies");
        const bool started = task.status == TaskStatus::ready ||
            task.status == TaskStatus::in_progress || task.status == TaskStatus::review ||
            task.status == TaskStatus::complete;
        if (started)
            for (const auto& other : graph.upstream(id)) {
                const auto* found = graph.find(other);
                if (found && found->status == TaskStatus::complete) continue;
                report(graph.diagnostics_, "task.state.inconsistent",
                       id + " is " + std::string(task_status_name(task.status)) + " but " +
                           other + " is not complete.",
                       names[id], "status", ValidationSeverity::warning);
            }
    }
    return graph;
}

const Task* TaskGraph::find(std::string_view id) const {
    const auto found = tasks_.find(id);
    return found == tasks_.end() ? nullptr : &found->second;
}

// Every task ID reached through dependencies, including missing ones.
std::set<std::string> TaskGraph::upstream(const std::string& id) const {
    std::set<std::string> seen;
    std::vector<std::string> open{id};
    while (!open.empty()) {
        const auto* task = find(open.back());
        open.pop_back();
        if (!task) continue;
        for (const auto& dependency : task->dependencies)
            if (seen.insert(dependency).second) open.push_back(dependency);
    }
    return seen;
}

bool TaskGraph::in_cycle(const std::string& id) const { return upstream(id).contains(id); }

std::vector<std::string> TaskGraph::order() const {
    std::vector<std::string> result;
    std::set<std::string> placed;
    for (;;) {
        const Task* next = nullptr;
        for (const auto& [id, task] : tasks_) {
            if (placed.contains(id) ||
                !std::all_of(task.dependencies.begin(), task.dependencies.end(),
                             [&](const auto& other) { return placed.contains(other); }))
                continue;
            if (!next || task.priority > next->priority) next = &task;
        }
        if (!next) return result;
        placed.insert(next->id);
        result.push_back(next->id);
    }
}

std::vector<std::string> TaskGraph::blockers(
    std::string_view id, const std::set<AssetId>& available_assets) const {
    const auto* task = find(id);
    if (!task) return {"No such task."};
    std::vector<std::string> result;
    if (task->status == TaskStatus::blocked) result.push_back(task->blocked_reason);
    if (in_cycle(task->id)) result.push_back("It is part of a dependency cycle.");
    for (const auto& other : upstream(task->id)) {
        const auto* found = find(other);
        if (!found) result.push_back("Task " + other + " is missing or invalid.");
        else if (found->status != TaskStatus::complete && other != task->id)
            result.push_back("Task " + other + " is not complete.");
    }
    for (const auto& asset : task->input_assets)
        if (!available_assets.contains(asset))
            result.push_back("Input asset " + asset.to_string() + " is not available.");
    return result;
}

core::Result<void> TaskGraph::transition(std::string_view id, const TaskTransition& change,
                                         const std::set<AssetId>& available_assets) {
    using S = TaskStatus;
    const auto found = tasks_.find(id);
    if (found == tasks_.end()) return refuse("task_not_found", "No such task.");
    auto task = found->second;
    const auto from = task.status;
    const auto to = change.to;
    if (!task_transition_allowed(from, to))
        return refuse("task_transition_not_allowed",
                      std::string(task_status_name(from)) + " cannot become " +
                          std::string(task_status_name(to)) + ".");

    const bool revision = from == S::review && to == S::ready;
    const bool reopened = from == S::complete;
    if (change.reason.empty() && (to == S::blocked || to == S::failed || revision || reopened))
        return refuse("task_reason_required", "This change needs a reason.");
    if ((to == S::in_progress || revision || (from == S::failed && to == S::pending)) &&
        task.attempts >= task.max_attempts)
        return refuse("task_attempts_exhausted", "No attempts are left.");
    if (to == S::ready || to == S::in_progress || to == S::complete) {
        const auto why = blockers(id, available_assets);
        if (!why.empty()) return refuse("task_not_ready", why.front());
    }
    if (to == S::complete) {
        if (task.outputs.empty() ||
            std::any_of(task.outputs.begin(), task.outputs.end(), [&](const auto& output) {
                return output.asset_id && !available_assets.contains(*output.asset_id);
            }))
            return refuse("task_outputs_missing", "Outputs are not listed or not available.");
        if (!fully_evidenced(task))
            return refuse("task_evidence_incomplete",
                          "Every acceptance criterion needs passing evidence.");
    }

    auto root = Json::parse(task.document);
    Json entry{{"from", task_status_name(from)}, {"to", task_status_name(to)},
               {"revision", task.revision}};
    if (!change.reason.empty()) entry["reason"] = change.reason;
    if (!change.actor.empty()) entry["actor"] = change.actor;

    if (to == S::in_progress) root["attempts"] = ++task.attempts;
    if (revision || reopened) root["revision"] = ++task.revision;
    if (reopened) root["attempts"] = task.attempts = 0;
    // Old proof does not cover new work; it moves to the history.
    if ((revision || to == S::pending) && root.contains("evidence")) {
        entry["evidence"] = root["evidence"];
        root.erase("evidence");
        task.evidence.clear();
    }
    root.erase("blocked_reason");
    root.erase("blocked_by");
    task.blocked_reason.clear();
    if (to == S::blocked) {
        root["blocked_reason"] = task.blocked_reason = change.reason;
        if (!change.blocked_by.empty()) root["blocked_by"] = Json::array({change.blocked_by});
    }
    root["status"] = task_status_name(to);
    root["history"].push_back(std::move(entry));

    task.status = to;
    // The text came from a caller and may hold bytes that are not UTF-8.
    task.document = root.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    found->second = std::move(task);
    return core::Result<void>::success();
}

core::Result<void> TaskGraph::add_evidence(std::string_view id, const TaskEvidence& evidence) {
    const auto found = tasks_.find(id);
    if (found == tasks_.end()) return refuse("task_not_found", "No such task.");
    auto& task = found->second;
    if (task.status != TaskStatus::in_progress && task.status != TaskStatus::review)
        return refuse("task_evidence_not_accepted",
                      "Evidence is recorded while in_progress or in review.");
    const auto& criteria = task.acceptance_criteria;
    if (evidence.reference.empty() ||
        std::find(criteria.begin(), criteria.end(), evidence.criterion) == criteria.end())
        return refuse("task_invalid_evidence",
                      "Evidence needs a listed criterion and a reference.");

    std::erase_if(task.evidence,
                  [&](const auto& item) { return item.criterion == evidence.criterion; });
    task.evidence.push_back(evidence);
    auto root = Json::parse(task.document);
    auto list = Json::array();
    for (const auto& item : task.evidence)
        list.push_back({{"criterion", item.criterion}, {"passed", item.passed},
                        {"reference", item.reference}});
    root["evidence"] = std::move(list);
    task.document = root.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    return core::Result<void>::success();
}

core::Result<void> TaskGraph::record(std::string_view id, std::string_view entry) {
    const auto found = tasks_.find(id);
    if (found == tasks_.end()) return refuse("task_not_found", "No such task.");
    auto parsed = Json::parse(entry.begin(), entry.end(), nullptr, false);
    if (!parsed.is_object() || !parsed.contains("validation"))
        return refuse("task_invalid_record", "A record is an object with a validation member.");
    auto& task = found->second;
    auto root = Json::parse(task.document);
    root["history"].push_back(std::move(parsed));
    task.document = root.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
    return core::Result<void>::success();
}

std::vector<std::string> TaskGraph::affected_by(const TaskChange& change) const {
    const std::set<AssetId> assets(change.assets.begin(), change.assets.end());
    const std::set<std::string> inputs(change.inputs.begin(), change.inputs.end());
    const std::set<std::string> changed(change.tasks.begin(), change.tasks.end());

    std::set<std::string> direct;
    std::set<std::string> sources = changed;
    for (const auto& [id, task] : tasks_) {
        const auto root = Json::parse(task.document);
        if (std::any_of(task.input_assets.begin(), task.input_assets.end(),
                        [&](const auto& asset) { return assets.contains(asset); }) ||
            holds_string(root.at("inputs"), inputs))
            direct.insert(id);
        // Work that depends on the producer of a changed asset may use it.
        for (const auto& output : task.outputs)
            if (output.asset_id && assets.contains(*output.asset_id)) sources.insert(id);
    }

    std::set<std::string> found = direct;
    for (const auto& [id, task] : tasks_) {
        const auto above = upstream(id);
        if (std::any_of(above.begin(), above.end(), [&](const auto& other) {
                return sources.contains(other) || direct.contains(other);
            }))
            found.insert(id);
    }

    std::vector<std::string> result;
    for (const auto& id : order())
        if (found.erase(id)) result.push_back(id);
    result.insert(result.end(), found.begin(), found.end()); // Unorderable ones.
    return result;
}

TaskTrace TaskGraph::trace(AssetId id) const {
    TaskTrace result;
    for (const auto& [task_id, task] : tasks_) {
        if (std::any_of(task.outputs.begin(), task.outputs.end(),
                        [&](const auto& output) { return output.asset_id == id; }))
            result.producers.push_back(task_id);
        if (std::find(task.input_assets.begin(), task.input_assets.end(), id) !=
            task.input_assets.end())
            result.consumers.push_back(task_id);
    }
    return result;
}

} // namespace retroforge::editor
