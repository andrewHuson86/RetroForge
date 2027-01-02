#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include <retroforge/editor/sprite_editing.hpp>

using namespace retroforge;
using Json = nlohmann::ordered_json;
namespace fs = std::filesystem;

namespace {
struct TempProject {
    fs::path path = fs::temp_directory_path() /
        ("retroforge-sprites-" + core::AssetId::generate().value().to_string());
    TempProject() { fs::copy(RETROFORGE_SAMPLES_DIR, path, fs::copy_options::recursive); }
    ~TempProject() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

editor::AssetOperations open(const fs::path& root) {
    auto opened = editor::AssetOperations::open(root);
    REQUIRE(opened);
    return std::move(opened).value();
}

// Only the header of a 64x32 PNG: enough to import and to read its size.
core::AssetId import_sheet(editor::AssetOperations& operations, const fs::path& root) {
    const char header[] = "\x89PNG\r\n\x1a\n\0\0\0\x0dIHDR\0\0\0\x40\0\0\0\x20";
    std::ofstream(root / "source.png", std::ios::binary).write(header, sizeof header - 1);
    const auto report = operations.import_media(root / "source.png", "art/sheet.png");
    REQUIRE(report.status);
    return *report.id;
}

core::SpriteData stored(const editor::AssetOperations& operations, core::AssetId id) {
    const auto decoded = editor::decode_asset(operations.read(id).value().document);
    REQUIRE(decoded);
    return dynamic_cast<const core::SpriteDefinition&>(*decoded.value()).data();
}
} // namespace

TEST_CASE("grid regions are whole cells inside the image", "[sprite_editing]") {
    const editor::SpriteGrid grid{{16, 16}, {1, 1}, {2, 2}};
    const core::Vec2i size{53, 35};
    CHECK(editor::grid_region(grid, size, {1, 1}, {1, 1}) == core::RectI{1, 1, 16, 16});
    CHECK(editor::grid_region(grid, size, {40, 20}, {2, 2}) == core::RectI{1, 1, 52, 34});
    CHECK_FALSE(editor::grid_region(grid, size, {0, 5}, {0, 5}));   // Margin.
    CHECK_FALSE(editor::grid_region(grid, size, {17, 5}, {17, 5})); // Spacing.
    CHECK_FALSE(editor::grid_region(grid, {52, 35}, {40, 5}, {40, 5})); // Partial cell.
    CHECK_FALSE(editor::grid_region({{0, 16}, {}, {}}, size, {1, 1}, {1, 1}));
}

TEST_CASE("pixel view maps zoomed positions to image pixels", "[sprite_editing]") {
    const editor::PixelView view{4, {10, 20}};
    CHECK(view.to_screen({3, 2}) == core::Vec2i{22, 28});
    CHECK(view.to_image({25, 31}) == core::Vec2i{3, 2});
    CHECK(view.to_image({9, 19}) == core::Vec2i{-1, -1});
    CHECK(editor::PixelView{0, {}}.to_image({5, 6}) == core::Vec2i{5, 6});
}

TEST_CASE("sprites are created, edited, saved and reloaded", "[sprite_editing]") {
    TempProject temp;
    auto operations = open(temp.path);
    const auto sheet = import_sheet(operations, temp.path);
    const auto size = editor::texture_size(operations, sheet);
    REQUIRE(size);
    CHECK(size.value() == core::Vec2i{64, 32});

    core::SpriteData data;
    data.source = {16, 0, 16, 16};
    data.origin = {8, 15};
    const auto created =
        editor::create_sprite(operations, "art/hero.sprite.json", "Hero", sheet, data);
    REQUIRE(created.status);
    const auto id = *created.id;
    CHECK(stored(open(temp.path), id) == data);

    data.source = {48, 16, 16, 16};
    data.flip_horizontal = true;
    REQUIRE(editor::update_sprite(operations, id, data).status);
    auto reloaded = open(temp.path);
    CHECK(stored(reloaded, id) == data);
    CHECK(reloaded.read(id).value().metadata.display_name == "Hero");
    CHECK_FALSE(reloaded.validate_asset(id).value().has_errors());
}

TEST_CASE("sprite writes refuse bad sources and textures", "[sprite_editing]") {
    TempProject temp;
    auto operations = open(temp.path);
    const auto sheet = import_sheet(operations, temp.path);
    core::SpriteData data;
    data.source = {56, 0, 16, 16};
    const auto outside =
        editor::create_sprite(operations, "art/bad.sprite.json", "Bad", sheet, data);
    CHECK(outside.status.error().code == "sprite_source_outside_image");
    CHECK_FALSE(fs::exists(temp.path / "art/bad.sprite.json"));

    data.source = {};
    const auto created =
        editor::create_sprite(operations, "art/whole.sprite.json", "Whole", sheet, data);
    REQUIRE(created.status);
    const auto before = operations.read(*created.id).value().document;
    data.source = {0, 24, 16, 16};
    CHECK_FALSE(editor::update_sprite(operations, *created.id, data).status);
    CHECK(operations.read(*created.id).value().document == before);
    CHECK(editor::update_sprite(operations, sheet, {}).status.error().code == "not_a_sprite");
    CHECK(editor::create_sprite(operations, "art/x.sprite.json", "X", *created.id, {})
              .status.error().code == "not_a_texture");
}
