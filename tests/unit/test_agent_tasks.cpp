#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include <retroforge/editor/agent_tasks.hpp>

namespace {
using namespace retroforge;
using namespace retroforge::editor;
using Json = nlohmann::json;
using Ids = std::vector<std::string>;

const std::string asset_text = "00000000-0000-4000-8000-000000000001";
const core::AssetId asset = core::AssetId::parse(asset_text).value();

Json task(const std::string& id, const Ids& dependencies = {}) {
    return {{"task_format", "retroforge.task"}, {"task_format_version", 1},
            {"task_id", id}, {"task_type", "sprite_set"}, {"title", "T"},
            {"description", "D"}, {"status", "pending"}, {"dependencies", dependencies},
            {"inputs", Json::object()},
            {"outputs", Json::array({{{"type", "image"}, {"path", "a.png"}}})},
            {"acceptance_criteria", {"Works."}}};
}

TaskGraph graph(const std::vector<Json>& tasks) {
    std::vector<TaskSource> sources;
    for (std::size_t i = 0; i < tasks.size(); ++i)
        sources.push_back({std::to_string(i) + ".json", tasks[i].dump()});
    return TaskGraph::load(sources);
}

std::size_t count(const TaskGraph& plan, const std::string& code) {
    std::size_t found = 0;
    for (const auto& message : plan.diagnostics().messages())
        if (message.code == code) ++found;
    return found;
}

std::string error(const core::Result<void>& result) {
    return result ? std::string{} : result.error().code;
}

std::string move_to(TaskGraph& plan, const std::string& id, TaskStatus status,
                    const std::set<core::AssetId>& available = {}) {
    return error(plan.transition(id, {status, "why", "agent", {}}, available));
}

void finish(TaskGraph& plan, const std::string& id) {
    REQUIRE(move_to(plan, id, TaskStatus::ready) == "");
    REQUIRE(move_to(plan, id, TaskStatus::in_progress) == "");
    REQUIRE(plan.add_evidence(id, {"Works.", true, "report.txt"}));
    REQUIRE(move_to(plan, id, TaskStatus::review) == "");
    REQUIRE(move_to(plan, id, TaskStatus::complete) == "");
}

Json repository_json(const char* path) {
    std::ifstream file(std::filesystem::path{RETROFORGE_SOURCE_DIR} / path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return Json::parse(text.str());
}
} // namespace

TEST_CASE("Task examples conform and the parser matches the schema", "[agent_tasks]") {
    const auto example = repository_json("docs/ai/examples/merchant-sprite-task.json");
    const auto parsed = parse_task(example.dump());
    REQUIRE(parsed.task);
    CHECK(parsed.diagnostics.empty());

    const auto schema = repository_json("docs/ai/schemas/task.schema.json");
    for (const auto& name : schema.at("required")) {
        auto document = example;
        document.erase(name.get<std::string>());
        CHECK_FALSE(parse_task(document.dump()).task);
    }
    // Every schema property is known, and rejects a value of the wrong type.
    for (const auto& property : schema.at("properties").items()) {
        auto document = example;
        document[property.key()] = nullptr;
        const auto result = parse_task(document.dump());
        CHECK_FALSE(result.task);
        for (const auto& message : result.diagnostics.messages())
            CHECK(message.code != "task.field.unknown");
    }
    for (const auto& name : schema.at("properties").at("status").at("enum")) {
        const auto status = name.get<std::string>();
        bool known = false;
        for (int i = 0; i <= static_cast<int>(TaskStatus::failed); ++i)
            known |= task_status_name(static_cast<TaskStatus>(i)) == status;
        CHECK(known);
    }
}

TEST_CASE("Invalid task documents are reported", "[agent_tasks]") {
    CHECK_FALSE(parse_task("{").task);
    CHECK_FALSE(parse_task("[]").task);
    auto text = task("A").dump();
    text.insert(1, "\"title\":\"x\",");
    CHECK_FALSE(parse_task(text).task);

    const auto rejects = [](const char* field, const Json& value) {
        auto document = task("A");
        document[field] = value;
        return !parse_task(document.dump()).task;
    };
    CHECK(rejects("extra", 1));
    CHECK(rejects("task_format_version", 2));
    CHECK(rejects("dependencies", {"B", "B"}));
    CHECK(rejects("acceptance_criteria", Json::array()));
    CHECK(rejects("outputs", Json::array({{{"type", "image"}}})));
    CHECK(rejects("input_assets", {"not-an-id"}));
    CHECK(rejects("attempts", 4));
    CHECK(rejects("priority", 1.5));
    CHECK(rejects("status", "blocked"));  // No reason.
    CHECK(rejects("status", "complete")); // No evidence.
}

TEST_CASE("Task dependencies are reported and ordered deterministically", "[agent_tasks]") {
    auto urgent = task("C");
    urgent["priority"] = 5;
    const auto plan = graph({task("B", {"A"}), task("A"), urgent});
    CHECK(plan.diagnostics().empty());
    CHECK(plan.order() == Ids{"C", "A", "B"});

    const auto broken = graph({task("A", {"B"}), task("B", {"A"}), task("C", {"A"}),
                               task("D", {"gone"}), task("E")});
    CHECK(count(broken, "task.dependency.cycle") == 2);
    CHECK(count(broken, "task.dependency.missing") == 1);
    CHECK(broken.order() == Ids{"E"});
    CHECK_FALSE(broken.blockers("C", {}).empty());
    CHECK(count(graph({task("A", {"A"})}), "task.dependency.cycle") == 1);

    const auto twice = graph({task("A"), task("A")});
    CHECK(count(twice, "task.id.duplicate") == 1);
    CHECK_FALSE(twice.find("A"));

    const std::vector<TaskSource> forward{{"1", task("A").dump()}, {"2", "{"}};
    const std::vector<TaskSource> backward{forward[1], forward[0]};
    CHECK(TaskGraph::load(forward).diagnostics().messages() ==
          TaskGraph::load(backward).diagnostics().messages());
}

TEST_CASE("Only documented task transitions are allowed", "[agent_tasks]") {
    using S = TaskStatus;
    const std::set<std::pair<S, S>> allowed{
        {S::pending, S::ready}, {S::pending, S::blocked}, {S::ready, S::in_progress},
        {S::ready, S::blocked}, {S::ready, S::pending}, {S::in_progress, S::review},
        {S::in_progress, S::blocked}, {S::in_progress, S::failed}, {S::blocked, S::pending},
        {S::blocked, S::failed},
        {S::review, S::complete}, {S::review, S::ready}, {S::review, S::failed},
        {S::complete, S::pending}, {S::failed, S::pending}};
    for (int from = 0; from < 7; ++from)
        for (int to = 0; to < 7; ++to)
            CHECK(task_transition_allowed(static_cast<S>(from), static_cast<S>(to)) ==
                  allowed.contains({static_cast<S>(from), static_cast<S>(to)}));
}

TEST_CASE("A task needs dependencies, inputs and evidence to progress", "[agent_tasks]") {
    auto second = task("B", {"A"});
    second["input_assets"] = {asset_text};
    auto plan = graph({task("A"), second});

    CHECK(plan.blockers("B", {}).size() == 2);
    CHECK(move_to(plan, "B", TaskStatus::ready, {asset}) == "task_not_ready");
    finish(plan, "A");
    CHECK(move_to(plan, "B", TaskStatus::ready) == "task_not_ready");
    REQUIRE(move_to(plan, "B", TaskStatus::ready, {asset}) == "");
    REQUIRE(move_to(plan, "B", TaskStatus::in_progress, {asset}) == "");
    CHECK(error(plan.add_evidence("B", {"Other.", true, "r"})) == "task_invalid_evidence");
    REQUIRE(plan.add_evidence("B", {"Works.", false, "r"}));
    REQUIRE(move_to(plan, "B", TaskStatus::review) == "");
    CHECK(move_to(plan, "B", TaskStatus::complete, {asset}) == "task_evidence_incomplete");
    // The changed document is itself valid.
    CHECK(parse_task(plan.find("B")->document).task);
}

TEST_CASE("Blocking, revisions and retries are bounded and recorded", "[agent_tasks]") {
    auto only = task("A");
    only["max_attempts"] = 2;
    auto plan = graph({only});
    CHECK(error(plan.transition("A", {TaskStatus::blocked, {}, {}, {}}, {})) ==
          "task_reason_required");
    REQUIRE(plan.transition("A", {TaskStatus::blocked, "No brief", "agent", "owner"}, {}));
    CHECK(plan.blockers("A", {}) == Ids{"No brief"});
    CHECK(parse_task(plan.find("A")->document).task);
    REQUIRE(move_to(plan, "A", TaskStatus::pending) == "");
    CHECK(plan.find("A")->blocked_reason.empty());

    REQUIRE(move_to(plan, "A", TaskStatus::ready) == "");
    REQUIRE(move_to(plan, "A", TaskStatus::in_progress) == "");
    REQUIRE(plan.add_evidence("A", {"Works.", false, "first"}));
    REQUIRE(move_to(plan, "A", TaskStatus::review) == "");
    REQUIRE(move_to(plan, "A", TaskStatus::ready) == "");
    CHECK(plan.find("A")->revision == 2);
    CHECK(plan.find("A")->evidence.empty());
    const auto history = Json::parse(plan.find("A")->document).at("history");
    CHECK(history.back().at("evidence")[0].at("reference") == "first");

    REQUIRE(move_to(plan, "A", TaskStatus::in_progress) == "");
    REQUIRE(move_to(plan, "A", TaskStatus::review) == "");
    CHECK(move_to(plan, "A", TaskStatus::ready) == "task_attempts_exhausted");
    REQUIRE(move_to(plan, "A", TaskStatus::failed) == "");
    CHECK(move_to(plan, "A", TaskStatus::pending) == "task_attempts_exhausted");
}

TEST_CASE("Changes identify downstream tasks and assets are traceable", "[agent_tasks]") {
    auto maker = task("A");
    maker["outputs"] = Json::array({{{"type", "sprite"}, {"asset_id", asset_text}}});
    auto user = task("C");
    user["input_assets"] = {asset_text};
    auto reader = task("D");
    reader["inputs"] = {{"briefs", {"style/art.md"}}};
    auto plan = graph({maker, task("B", {"A"}), user, reader, task("E", {"D"}), task("F")});

    CHECK(plan.affected_by({{asset}, {}, {}}) == Ids{"B", "C"});
    CHECK(plan.affected_by({{}, {"style/art.md"}, {}}) == Ids{"D", "E"});
    CHECK(plan.affected_by({{}, {}, {"A"}}) == Ids{"B"});
    CHECK(plan.trace(asset).producers == Ids{"A"});
    CHECK(plan.trace(asset).consumers == Ids{"C"});

    CHECK(move_to(plan, "A", TaskStatus::ready) == "");
    CHECK(move_to(plan, "A", TaskStatus::in_progress) == "");
    REQUIRE(plan.add_evidence("A", {"Works.", true, "r"}));
    CHECK(move_to(plan, "A", TaskStatus::review) == "");
    CHECK(move_to(plan, "A", TaskStatus::complete) == "task_outputs_missing");
    CHECK(move_to(plan, "A", TaskStatus::complete, {asset}) == "");

    // Reopening upstream work stops downstream work from starting.
    finish(plan, "B");
    REQUIRE(move_to(plan, "A", TaskStatus::pending) == "");
    CHECK(plan.find("A")->revision == 2);
    const auto reloaded = graph({Json::parse(plan.find("A")->document),
                                 Json::parse(plan.find("B")->document)});
    CHECK(count(reloaded, "task.state.inconsistent") == 1);
}
