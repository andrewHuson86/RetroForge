// Checks the role prompts in docs/ai/prompts and parses their JSON examples.
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/editor/agent_tasks.hpp>

namespace {
namespace fs = std::filesystem;

const fs::path prompts = fs::path{RETROFORGE_SOURCE_DIR} / "docs/ai/prompts";

// Without carriage returns, so a Windows checkout reads the same.
std::string read_prompt(const std::string& name) {
    std::ifstream file(prompts / name, std::ios::binary);
    std::ostringstream stream;
    stream << file.rdbuf();
    std::string text = stream.str();
    std::erase(text, '\r');
    return text;
}

std::vector<std::string> json_blocks(const std::string& text) {
    const std::string open = "```json\n";
    std::vector<std::string> blocks;
    for (auto start = text.find(open); start != std::string::npos;
         start = text.find(open, start)) {
        start += open.size();
        const auto end = text.find("\n```", start);
        if (end == std::string::npos) break;
        blocks.push_back(text.substr(start, end - start));
        start = end;
    }
    return blocks;
}
} // namespace

TEST_CASE("Every agent role has a complete prompt", "[agent_prompts]") {
    const std::vector<std::string> roles{
        "orchestrator",
        "planner",
        "analyst",
        "character-designer",
        "sprite-artist",
        "animation-designer",
        "map-designer",
        "item-designer",
        "quest-designer",
        "dialogue-writer",
        "event-designer",
        "audio-designer",
        "integration",
        "validation",
        "revision",
    };
    const std::vector<std::string> headings{
        "Objective",
        "Inputs",
        "Discovery",
        "Permitted actions",
        "Output",
        "Dependencies",
        "Acceptance criteria",
        "Handoff",
        "Blockers and unsupported needs",
    };
    const auto index = read_prompt("README.md");
    for (const auto& role : roles) {
        INFO(role);
        const auto text = read_prompt(role + ".md");
        CHECK(index.find("(" + role + ".md)") != std::string::npos);
        CHECK(text.find("(shared.md)") != std::string::npos);
        for (const auto& heading : headings) {
            INFO(heading);
            CHECK(text.find("\n## " + heading + "\n") != std::string::npos);
        }
    }
}

TEST_CASE("Agent prompt examples pass the parsers", "[agent_prompts]") {
    std::vector<retroforge::editor::TaskSource> tasks;
    int assets = 0;
    for (const auto& file : fs::directory_iterator(prompts)) {
        for (const auto& block : json_blocks(read_prompt(file.path().filename().string()))) {
            INFO(block);
            const auto document = nlohmann::json::parse(block);
            if (document.contains("task_format")) {
                CHECK(retroforge::editor::parse_task(block).task.has_value());
                tasks.push_back({document.at("task_id").get<std::string>(), block});
            } else {
                // Add a codec here before adding an example of another kind.
                REQUIRE(document.at("asset").at("kind") == "sprite");
                retroforge::core::JsonSpriteDefinitionCodec codec;
                CHECK(static_cast<bool>(codec.deserialize(block)));
                ++assets;
            }
        }
    }
    CHECK(assets == 1);
    REQUIRE(tasks.size() == 2);
    CHECK(retroforge::editor::TaskGraph::load(tasks).order().size() == 2);
}
