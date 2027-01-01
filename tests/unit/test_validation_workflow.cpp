#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/editor/validation_workflow.hpp>

using namespace retroforge;
using namespace retroforge::editor;
using core::FileSystem;
using Json = nlohmann::json;
namespace fs = std::filesystem;

namespace {
struct TempProject {
    fs::path path = fs::temp_directory_path() /
        ("retroforge-workflow-" + core::AssetId::generate().value().to_string());
    TempProject() { fs::copy(RETROFORGE_SAMPLES_DIR, path, fs::copy_options::recursive); }
    ~TempProject() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    std::string read(const std::string& name) const {
        return FileSystem::read_text_file(path / name).value();
    }
    void write(const std::string& name, const std::string& text) const {
        REQUIRE(FileSystem::atomic_write_text_file(path / name, text));
    }
};

const std::string sprite = "tiles/grass.sprite.json";
const std::string grass = "00000000-0000-4000-9000-000000000010";

Json task(const std::string& id, Json outputs, Json dependencies = Json::array()) {
    return {{"task_format", "retroforge.task"}, {"task_format_version", 1},
            {"task_id", id}, {"task_type", "sprite_set"}, {"title", "T"},
            {"description", "D"}, {"status", "review"}, {"dependencies", dependencies},
            {"assigned_agent", id + "-agent"}, {"inputs", Json::object()},
            {"outputs", outputs}, {"acceptance_criteria", {"Works."}},
            {"evidence", {{{"criterion", "Works."}, {"passed", true}, {"reference", "r"}}}}};
}

Json sprite_output() { return {{{"type", "sprite"}, {"path", sprite}, {"asset_id", grass}}}; }

TaskGraph graph(const std::vector<Json>& tasks) {
    std::vector<TaskSource> sources;
    for (const auto& item : tasks)
        sources.push_back({item.at("task_id").get<std::string>(), item.dump()});
    return TaskGraph::load(sources);
}

AssetOperations open(const TempProject& temp) {
    auto opened = AssetOperations::open(temp.path);
    REQUIRE(opened);
    return std::move(opened).value();
}

// Removes the sprite's texture dependency, which its validator requires.
std::string broken(const std::string& text) {
    auto document = Json::parse(text);
    document["asset"]["dependencies"] = Json::array();
    return document.dump(2);
}

bool has_state(const ValidationReport& report, CheckState state) {
    return std::any_of(report.checks.begin(), report.checks.end(),
        [&](const auto& check) { return check.state == state; });
}
} // namespace

TEST_CASE("valid outputs pass and complete a task", "[validation_workflow]") {
    TempProject temp;
    auto assets = open(temp);
    auto plan = graph({task("A", sprite_output())});

    const auto report = complete_task(plan, "A", assets, "reviewer");
    REQUIRE(report);
    CHECK(report.value().outcome() == ValidationOutcome::passed);
    CHECK(plan.find("A")->status == TaskStatus::complete);
    const auto json = Json::parse(report.value().to_json());
    CHECK(json.at("format") == "retroforge.validation_report");
    CHECK(json.at("outcome") == "passed");
    CHECK(json.at("check_counts").at("failed") == 0);
    CHECK(Json::parse(plan.find("A")->document).at("history")[0].at("validation") == json);
    CHECK(parse_task(plan.find("A")->document).task);
}

TEST_CASE("warnings, skipped and unavailable checks are not failures or passes",
          "[validation_workflow]") {
    TempProject temp;
    temp.write("art.png", "not read");
    auto assets = open(temp);
    auto declared = task("A", sprite_output());
    declared["validation"] = {{{"kind", "schema"}, {"target", "outputs"}},
                              {{"kind", "visual_review"}, {"target", "outputs"}}};
    auto media = task("M", {{{"type", "image"}, {"path", "art.png"}}});
    auto empty = task("E", Json::array());
    auto plan = graph({declared, media, empty});

    for (const auto* id : {"A", "M"}) {
        const auto report = validate_task(plan, id, assets);
        REQUIRE(report);
        CHECK(report.value().outcome() == ValidationOutcome::not_validated);
        CHECK(has_state(report.value(), CheckState::unavailable));
    }
    CHECK(has_state(validate_task(plan, "E", assets).value(), CheckState::skipped));
    CHECK(complete_task(plan, "A", assets, "r").error().code == "validation_incomplete");
    CHECK(plan.find("A")->status == TaskStatus::review);

    ValidationOptions options;
    options.validators["visual_review"] = [](const Task&, const std::string&,
                                             const AssetOperations&) {
        core::ValidationResult result;
        result.add({core::ValidationSeverity::warning, "art.dim", "Dim.", std::nullopt,
                    "image", "", ""});
        return result;
    };
    const auto report = complete_task(plan, "A", assets, "r", false, options);
    REQUIRE(report);
    CHECK(report.value().outcome() == ValidationOutcome::passed);
    CHECK(has_state(report.value(), CheckState::warning));
}

TEST_CASE("a finding is traced through a revision to its fix", "[validation_workflow]") {
    TempProject temp;
    const auto good = temp.read(sprite);
    temp.write(sprite, broken(good));
    auto assets = open(temp);
    auto plan = graph({task("A", sprite_output())});

    const auto first = request_revision(plan, "A", assets, "reviewer");
    REQUIRE(first);
    CHECK(first.value().outcome() == ValidationOutcome::failed);
    CHECK(plan.find("A")->status == TaskStatus::ready);
    CHECK(plan.find("A")->revision == 2);
    std::string id;
    for (const auto& check : first.value().checks)
        for (const auto& finding : check.findings)
            if (check.check == "output" &&
                finding.diagnostic.severity == core::ValidationSeverity::error) {
                id = finding.id;
                CHECK(finding.task_id == "A");
                CHECK(finding.agent == "A-agent");
                CHECK(finding.diagnostic.file_path == sprite);
                CHECK(finding.diagnostic.asset_id);
            }
    REQUIRE_FALSE(id.empty());
    const auto history = Json::parse(plan.find("A")->document).at("history");
    CHECK(history.back().at("reason").get<std::string>().find(id) != std::string::npos);

    temp.write(sprite, good); // The snapshot is reloaded by the workflow.
    const auto second = validate_and_record(plan, "A", assets);
    REQUIRE(second);
    CHECK(second.value().revision == 2);
    CHECK(second.value().outcome() == ValidationOutcome::passed);
    CHECK(std::count(second.value().resolved.begin(), second.value().resolved.end(), id) == 1);
}

TEST_CASE("missing outputs fail and other tasks' errors are not revised here",
          "[validation_workflow]") {
    TempProject temp;
    auto assets = open(temp);
    auto plan = graph({task("A", sprite_output()),
                       task("B", {{{"type", "sprite"}, {"path", "no/such.json"}}})});
    const auto missing = validate_task(plan, "B", assets);
    REQUIRE(missing);
    CHECK(missing.value().outcome() == ValidationOutcome::failed);

    temp.write(sprite, broken(temp.read(sprite)));
    CHECK(complete_task(plan, "A", assets, "r").error().code == "validation_failed");
    temp.write("other.json", "{");
    auto other = graph({task("C", {{{"type", "file"}, {"path", "retroforge.project.json"}}}),
                        task("A", sprite_output())});
    CHECK(request_revision(other, "C", assets, "r").error().code ==
          "validation_nothing_to_revise");
    CHECK(other.find("C")->status == TaskStatus::review);
}

TEST_CASE("changed outputs and downstream tasks are revalidated", "[validation_workflow]") {
    TempProject temp;
    auto assets = open(temp);
    auto waiting = task("C", sprite_output(), {"B"});
    waiting["status"] = "pending";
    auto plan = graph({task("A", sprite_output()), task("B", sprite_output(), {"A"}), waiting,
                       task("Z", sprite_output())});

    const auto result = revalidate(plan, {{}, {}, {"A"}}, assets);
    REQUIRE(result);
    REQUIRE(result.value().reports.size() == 2);
    CHECK(result.value().reports[0].task_id == "A");
    CHECK(result.value().reports[0].downstream == std::vector<std::string>{"B", "C"});
    CHECK(result.value().reports[1].task_id == "B");
    CHECK(result.value().not_run == std::vector<std::string>{"C"});
    CHECK(Json::parse(plan.find("B")->document).at("history").size() == 1);
    CHECK_FALSE(Json::parse(plan.find("Z")->document).contains("history"));

    const auto by_asset = revalidate(plan, {{core::AssetId::parse(grass).value()}, {}, {}}, assets);
    REQUIRE(by_asset);
    CHECK(by_asset.value().reports.size() == 3);
}
