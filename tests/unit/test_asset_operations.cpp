#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <regex>
#include <string>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/editor/asset_operations.hpp>

using namespace retroforge;
using retroforge::core::FileSystem;
using Json = nlohmann::ordered_json;
namespace fs = std::filesystem;

namespace {
struct TempProject {
    fs::path path = fs::temp_directory_path() /
        ("retroforge-operations-" + core::AssetId::generate().value().to_string());
    TempProject() { fs::copy(RETROFORGE_SAMPLES_DIR, path, fs::copy_options::recursive); }
    ~TempProject() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

core::AssetId id_of(const char* text) { return core::AssetId::parse(text).value(); }
const auto grass = id_of("00000000-0000-4000-9000-000000000010");
const auto fresh = id_of("00000000-0000-4000-a000-000000000001");
const auto absent = id_of("00000000-0000-4000-a000-0000000000ff");

std::string read_file(const fs::path& path) { return FileSystem::read_text_file(path).value(); }

editor::AssetOperations open(const fs::path& root) {
    auto opened = editor::AssetOperations::open(root);
    REQUIRE(opened);
    return std::move(opened).value();
}

// A new asset document based on the grass sprite.
Json copy_of_grass(const editor::AssetOperations& operations) {
    auto document = Json::parse(operations.read(grass).value().document);
    document["asset"]["id"] = fresh.to_string();
    return document;
}

bool has_code(const core::ValidationResult& result, const std::string& code) {
    return std::any_of(result.messages().begin(), result.messages().end(),
        [&](const auto& message) { return message.code == code; });
}
} // namespace

TEST_CASE("assets are read, queried and resolved", "[asset_operations]") {
    const auto operations = open(RETROFORGE_SAMPLES_DIR);
    const auto info = operations.read(grass);
    REQUIRE(info);
    CHECK(info.value().relative_path == "tiles/grass.sprite.json");
    CHECK(info.value().dependents.size() == 1);
    CHECK(info.value().document == read_file(fs::path(RETROFORGE_SAMPLES_DIR) / "tiles/grass.sprite.json"));
    CHECK(operations.read(absent).error().code == "asset_not_found");

    const auto users = operations.query({std::nullopt, "", grass});
    REQUIRE(users.size() == 1);
    CHECK(users[0].metadata.id == info.value().dependents[0]);
    CHECK(operations.query({core::AssetKind::sprite, "GRASS", std::nullopt}).size() == 1);

    // The sprite's texture comes before the sprite.
    const auto required = operations.required_assets(users[0].metadata.id);
    REQUIRE(required);
    REQUIRE(required.value().size() == 2);
    CHECK(required.value()[1] == grass);
    CHECK_FALSE(operations.validate().has_errors());
    CHECK(operations.validate_asset(grass).value().empty());
}

TEST_CASE("create writes a valid asset once", "[asset_operations]") {
    TempProject temp;
    auto operations = open(temp.path);
    const auto text = copy_of_grass(operations).dump(2);

    CHECK(operations.check(text).status);
    CHECK_FALSE(fs::exists(temp.path / "new"));
    const auto created = operations.create("new/copy.sprite.json", text);
    REQUIRE(created.status);
    CHECK(created.id == fresh);
    CHECK(read_file(temp.path / "new/copy.sprite.json") == text);
    CHECK(operations.read(fresh));
    CHECK(open(temp.path).read(fresh));

    CHECK(operations.create("again.json", text).status.error().code == "duplicate_asset_id");
    CHECK_FALSE(fs::exists(temp.path / "again.json"));
}

TEST_CASE("create refuses unusable paths and documents", "[asset_operations]") {
    TempProject temp;
    auto operations = open(temp.path);
    const auto text = copy_of_grass(operations).dump(2);
    const auto code = [&](std::string_view path, const std::string& document) {
        const auto report = operations.create(path, document);
        REQUIRE_FALSE(report.status);
        CHECK(has_code(report.diagnostics, report.status.error().code));
        return report.status.error().code;
    };
    CHECK(code("../escape.json", text) == "resource_path_escape");
    CHECK(code((temp.path / "absolute.json").string(), text) == "invalid_resource_path");
    CHECK(code("sprite.txt", text) == "invalid_asset_path");
    CHECK(code("sub/RetroForge.project.json", text) == "invalid_asset_path");
    CHECK(code("tiles/grass.sprite.json", text) == "asset_path_exists");
    CHECK(code("bad.json", "not json") == "unreadable_asset");

    // Made by someone else after the snapshot was taken.
    REQUIRE(FileSystem::write_text_file(temp.path / "late.json", "{}"));
    CHECK(code("late.json", text) == "asset_path_exists");
    CHECK(read_file(temp.path / "late.json") == "{}");
    CHECK(operations.read(fresh).error().code == "asset_not_found");
}

TEST_CASE("update keeps the ID, unknown members and other files", "[asset_operations]") {
    TempProject temp;
    auto operations = open(temp.path);
    const auto other = temp.path / "tiles/grass.tile.json";
    const auto untouched = read_file(other);
    auto document = Json::parse(operations.read(grass).value().document);
    document["asset"]["display_name"] = "Meadow";
    document["tool_note"] = "kept";

    REQUIRE(operations.update(grass, document.dump(2)).status);
    const auto saved = Json::parse(read_file(temp.path / "tiles/grass.sprite.json"));
    CHECK(saved["asset"]["display_name"] == "Meadow");
    CHECK(saved["asset"]["id"] == grass.to_string());
    CHECK(saved["tool_note"] == "kept");
    CHECK(read_file(other) == untouched);
    CHECK(operations.read(grass).value().metadata.display_name == "Meadow");

    document["asset"]["id"] = fresh.to_string();
    CHECK(operations.update(grass, document.dump()).status.error().code == "asset_identity_changed");
    CHECK(operations.update(absent, document.dump()).status.error().code == "asset_not_found");

    REQUIRE(FileSystem::write_text_file(temp.path / "tiles/grass.sprite.json", "changed"));
    document["asset"]["id"] = grass.to_string();
    CHECK(operations.update(grass, document.dump()).status.error().code == "file_changed_on_disk");
    CHECK(read_file(temp.path / "tiles/grass.sprite.json") == "changed");
}

TEST_CASE("a change that adds errors is refused with diagnostics", "[asset_operations]") {
    TempProject temp;
    auto operations = open(temp.path);
    // A tile used as a sprite's texture is the wrong kind for the graph's users.
    const auto users = operations.query({std::nullopt, "", grass});
    auto tile = Json::parse(users.at(0).document);
    const auto texture = operations.required_assets(grass).value().at(0);
    for (auto& dependency : tile["asset"]["dependencies"])
        if (dependency["role"] == "sprite") dependency["asset_id"] = texture.to_string();

    const auto file = temp.path / users[0].relative_path;
    const auto before = read_file(file);
    const auto report = operations.update(users[0].metadata.id, tile.dump(2));
    REQUIRE_FALSE(report.status);
    CHECK(report.status.error().code == "validation_failed");
    REQUIRE(has_code(report.diagnostics, "project.tile.not_a_sprite"));
    CHECK(report.diagnostics.messages()[0].file_path == users[0].relative_path);
    CHECK(read_file(file) == before);
    CHECK(operations.read(users[0].metadata.id).value().document == before);
}

TEST_CASE("missing references warn and a broken asset can be repaired", "[asset_operations]") {
    TempProject temp;
    auto operations = open(temp.path);
    auto document = copy_of_grass(operations);
    const auto good = document["asset"]["dependencies"];
    document["asset"]["dependencies"][0]["asset_id"] = absent.to_string();

    const auto created = operations.create("loose.sprite.json", document.dump(2));
    REQUIRE(created.status);
    CHECK(has_code(created.diagnostics, "project.dependency.missing"));
    CHECK(operations.required_assets(fresh).error().code == "unresolved_dependencies");
    CHECK(has_code(operations.validate_asset(fresh).value(), "project.dependency.missing"));
    CHECK(operations.validate(core::ValidationProfile::build()).has_errors());

    document["asset"]["dependencies"] = good;
    const auto repaired = operations.update(fresh, document.dump(2));
    CHECK(repaired.status);
    CHECK(repaired.diagnostics.empty());
}

TEST_CASE("unsupported operations are listed and reported", "[asset_operations]") {
    TempProject temp;
    auto operations = open(temp.path);
    CHECK(operations.remove(grass).error().code == "unsupported_operation");
    CHECK(operations.import_media("a.png").error().code == "unsupported_operation");
    CHECK(operations.export_media(grass, "a.png").error().code == "unsupported_operation");
    CHECK(operations.read(grass));

    const auto registry = Json::parse(read_file(
        fs::path(RETROFORGE_SOURCE_DIR) / "docs/ai/capabilities.json"));
    const auto& listed = registry.at("asset_operations").at("operations");
    REQUIRE(listed.size() == editor::asset_operations().size());
    std::size_t index = 0;
    for (const auto& operation : editor::asset_operations()) {
        CHECK(listed[index].at("id") == std::string(operation.name));
        CHECK(listed[index].at("supported") == operation.supported);
        ++index;
    }
}

TEST_CASE("asset operations run every engine validator", "[asset_operations]") {
    const auto root = fs::path(RETROFORGE_SOURCE_DIR);
    const auto source = read_file(root / "editors/framework/src/asset_operations.cpp");
    const std::regex declaration(R"(class (\w+) final : public I(?:Object|Project)Validator)");
    std::size_t count = 0;
    for (const auto& file : fs::directory_iterator(root / "shared/core/include/retroforge/core")) {
        const auto header = read_file(file.path());
        for (std::sregex_iterator it(header.begin(), header.end(), declaration), end; it != end; ++it) {
            INFO((*it)[1].str());
            CHECK(std::regex_search(source, std::regex("\\b" + (*it)[1].str() + "\\b")));
            ++count;
        }
    }
    CHECK(count > 30);
}
