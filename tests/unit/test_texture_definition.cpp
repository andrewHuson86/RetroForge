#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/texture_definition.hpp>
#include <retroforge/editor/asset_operations.hpp>

using namespace retroforge;
using Json = nlohmann::ordered_json;
namespace fs = std::filesystem;

namespace {
const auto tileset = core::AssetId::parse("00000000-0000-4000-9000-000000000001").value();

std::string document(const Json& texture) {
    auto result = Json::parse(core::FileSystem::read_text_file(
        fs::path(RETROFORGE_SAMPLES_DIR) / "tiles/tileset.texture.json").value());
    if (!texture.is_null()) result["asset"]["texture"] = texture;
    return result.dump(2);
}

const core::ValidationMessage* find(const core::ValidationResult& result, const std::string& code) {
    const auto& all = result.messages();
    const auto found = std::find_if(all.begin(), all.end(),
        [&](const auto& message) { return message.code == code; });
    return found == all.end() ? nullptr : &*found;
}
} // namespace

TEST_CASE("texture documents may name a PNG inside the project", "[texture]") {
    const core::JsonTextureDefinitionCodec codec;
    for (const auto& text : {document(nullptr), document({{"file", "art/Tiles.PNG"}})}) {
        const auto read = codec.deserialize(text);
        REQUIRE(read);
        const auto written = codec.serialize(*read.value());
        REQUIRE(written);
        CHECK(Json::parse(written.value()) == Json::parse(text));
    }
    for (const char* file : {"", "/a.png", "../a.png", "art/../a.png", "./a.png", "art//a.png",
                             "art\\a.png", "C:/a.png", "a.bmp", "png", "art/"}) {
        INFO(file);
        CHECK_FALSE(codec.deserialize(document({{"file", file}})));
    }
    CHECK_FALSE(codec.deserialize(document(Json::object())));
    CHECK_FALSE(codec.deserialize(document({{"file", 1}})));
    CHECK_FALSE(codec.deserialize(document("a.png")));
}

TEST_CASE("asset operations check texture image files", "[texture]") {
    struct Temp {
        fs::path path = fs::temp_directory_path() /
            ("retroforge-texture-" + core::AssetId::generate().value().to_string());
        Temp() { fs::copy(RETROFORGE_SAMPLES_DIR, path, fs::copy_options::recursive); }
        ~Temp() { std::error_code ignored; fs::remove_all(path, ignored); }
    } temp;
    auto opened = editor::AssetOperations::open(temp.path);
    REQUIRE(opened);
    auto operations = std::move(opened).value();
    const auto text = document({{"file", "tiles/tileset.png"}});

    // Missing: a warning while editing, an error for a build.
    REQUIRE(operations.update(tileset, text).status);
    const auto editing = operations.validate_asset(tileset).value();
    const auto* missing = find(editing, "asset.texture.file_missing");
    REQUIRE(missing);
    CHECK(missing->severity == core::ValidationSeverity::warning);
    CHECK(missing->file_path == "tiles/tileset.texture.json");
    CHECK(operations.validate(core::ValidationProfile::build()).has_errors());

    REQUIRE(core::FileSystem::write_text_file(temp.path / "tiles/tileset.png", "not an image"));
    CHECK(find(operations.validate(), "asset.texture.file_not_png"));
    CHECK(find(operations.check(text).diagnostics, "asset.texture.file_not_png"));

    // Only the signature is checked.
    REQUIRE(core::FileSystem::write_text_file(
        temp.path / "tiles/tileset.png", "\x89PNG\r\n\x1a\n"));
    CHECK(operations.validate_asset(tileset).value().empty());
}
