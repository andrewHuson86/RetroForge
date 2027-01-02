#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/identifiers.hpp>
#include <retroforge/editor/session.hpp>
#include <retroforge/editor/settings.hpp>

using namespace retroforge;
using retroforge::core::FileSystem;
namespace fs = std::filesystem;

namespace {
struct TempProject {
    fs::path path = fs::temp_directory_path() /
        ("retroforge-editor-" + core::AssetId::generate().value().to_string());
    TempProject() { fs::copy(RETROFORGE_SAMPLES_DIR, path, fs::copy_options::recursive); }
    ~TempProject() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

const auto grass = core::AssetId::parse("00000000-0000-4000-9000-000000000010").value();

std::string read(const fs::path& path) { return FileSystem::read_text_file(path).value(); }
} // namespace

TEST_CASE("the sample project opens with every asset document", "[editor]") {
    const auto opened = editor::Project::open(RETROFORGE_SAMPLES_DIR);
    REQUIRE(opened);
    const auto& project = opened.value();
    CHECK(project.name() == "RetroForge samples");
    std::size_t files = 0;
    for (const auto& entry : fs::recursive_directory_iterator(RETROFORGE_SAMPLES_DIR))
        if (entry.path().extension() == ".json") ++files;
    CHECK(project.assets().size() == files - 1); // All but the project file.
    REQUIRE(project.find(grass));
    CHECK(project.filter("GRASS").size() == 2);
    CHECK(project.filter("no such asset").empty());
}

TEST_CASE("a property edit saves, undoes and redoes", "[editor]") {
    TempProject temp;
    editor::Session session;
    REQUIRE(session.open(temp.path));
    session.select(grass);
    REQUIRE(session.selected());
    const auto path = session.selected()->path;
    const auto original = read(path);

    REQUIRE(session.set_field(editor::AssetField::display_name, "Meadow grass"));
    CHECK(session.dirty());
    CHECK(read(path) == original);
    REQUIRE(session.save_all());
    CHECK_FALSE(session.dirty());

    const auto saved = editor::decode_asset(read(path));
    REQUIRE(saved);
    CHECK(saved.value()->metadata().display_name == "Meadow grass");
    CHECK(saved.value()->metadata().dependencies.size() == 1);
    CHECK(read(path).find("\"flip_vertical\"") != std::string::npos);

    REQUIRE(session.undo());
    CHECK(session.dirty());
    CHECK(session.selected()->text == original);
    REQUIRE(session.save_all());
    CHECK(read(path) == original);
    REQUIRE(session.redo());
    CHECK(session.selected()->definition->metadata().display_name == "Meadow grass");
}

TEST_CASE("rejected and unchanged edits leave no history", "[editor]") {
    TempProject temp;
    editor::Session session;
    CHECK_FALSE(session.set_field(editor::AssetField::display_name, "x"));
    REQUIRE(session.open(temp.path));
    session.select(grass);
    CHECK_FALSE(session.set_field(editor::AssetField::display_name, ""));
    CHECK_FALSE(session.set_field(editor::AssetField::description, "\xff"));
    CHECK(session.set_field(editor::AssetField::display_name, "Grass"));
    CHECK_FALSE(session.history().can_undo());
    CHECK_FALSE(session.dirty());
    CHECK_FALSE(session.undo());
    CHECK_FALSE(session.log().entries().empty());
}

TEST_CASE("save does not overwrite an external change", "[editor]") {
    TempProject temp;
    editor::Session session;
    REQUIRE(session.open(temp.path));
    session.select(grass);
    const auto path = session.selected()->path;
    REQUIRE(session.set_field(editor::AssetField::description, "edited"));
    REQUIRE(FileSystem::write_text_file(path, "external"));
    CHECK_FALSE(session.save_all());
    CHECK(read(path) == "external");
    CHECK(session.dirty());
}

TEST_CASE("bad project content is reported", "[editor]") {
    TempProject temp;
    REQUIRE(FileSystem::write_text_file(temp.path / "broken.json", "{"));
    REQUIRE(FileSystem::write_text_file(temp.path / "other.json", "{}"));
    fs::copy_file(temp.path / "tiles" / "grass.sprite.json", temp.path / "zz_copy.json");
    fs::remove(temp.path / "tiles" / "tileset.texture.json");

    const auto opened = editor::Project::open(temp.path);
    REQUIRE(opened);
    const auto issues = opened.value().issues(); // Named: messages() refers into it.
    std::size_t broken = 0, duplicate = 0, other = 0, missing = 0;
    for (const auto& message : issues.messages()) {
        if (message.file_path == "broken.json") ++broken;
        if (message.file_path == "other.json") ++other;
        if (message.code == "duplicate_asset_id") ++duplicate;
        if (message.code.find("missing") != std::string::npos) ++missing;
    }
    CHECK(broken == 1);
    CHECK(duplicate == 1);
    CHECK(other == 0);
    CHECK(missing >= 1);
}

TEST_CASE("a failed open keeps the current project", "[editor]") {
    TempProject temp;
    editor::Session session;
    REQUIRE(session.open(temp.path));
    CHECK_FALSE(session.open(temp.path / "tiles"));
    REQUIRE(FileSystem::write_text_file(temp.path / "tiles" / "retroforge.project.json",
                                        R"({"format":"retroforge.project","format_version":2,"name":"x"})"));
    CHECK_FALSE(session.open(temp.path / "tiles"));
    REQUIRE(session.project());
    CHECK(session.project()->root() == temp.path);
}

TEST_CASE("editor settings round trip", "[editor]") {
    TempProject temp;
    const auto path = temp.path / "settings.cfg";
    CHECK(editor::load_settings(path).value() == editor::EditorSettings{});
    editor::EditorSettings settings;
    for (int i = 0; i < 12; ++i) settings.add_recent("p" + std::to_string(i));
    settings.add_recent("p5");
    CHECK(settings.recent_projects.size() == 10);
    CHECK(settings.recent_projects.front() == "p5");
    settings.ui_scale = 1.5f;
    settings.show_log = false;
    REQUIRE(editor::save_settings(path, settings));
    CHECK(editor::load_settings(path).value() == settings);
    REQUIRE(FileSystem::write_text_file(path, R"({"ui_scale":"big"})"));
    CHECK_FALSE(editor::load_settings(path));
}

TEST_CASE("a session imports and removes assets only when saved", "[editor]") {
    TempProject temp;
    TempProject outside;
    const auto source = outside.path / "hero.png";
    REQUIRE(FileSystem::write_text_file(source, "\x89PNG\r\n\x1a\n"));
    editor::Session session;
    CHECK(session.import_media(source, "art/hero.png").error().code == "no_project");
    REQUIRE(session.open(temp.path));
    session.select(grass);
    REQUIRE(session.set_field(editor::AssetField::display_name, "Meadow grass"));
    CHECK(session.import_media(source, "art/hero.png").error().code == "unsaved_changes");
    CHECK(session.remove_asset(grass).error().code == "unsaved_changes");
    REQUIRE(session.save_all());

    REQUIRE(session.import_media(source, "art/hero.png"));
    REQUIRE(session.selected());
    CHECK(session.selected()->relative_path == "art/hero.texture.json");
    CHECK_FALSE(session.history().can_undo());
    const auto imported = session.selected()->definition->id();
    const auto document = session.selected()->path;

    CHECK(session.import_media(source, "art/hero.png").error().code == "media_path_exists");
    CHECK(session.remove_asset(grass).error().code == "asset_in_use");

    const auto original = read(document);
    REQUIRE(FileSystem::write_text_file(document, original + "\n"));
    CHECK(session.remove_asset(imported).error().code == "asset_changed_on_disk");
    CHECK(fs::exists(document));
    REQUIRE(FileSystem::write_text_file(document, original));

    REQUIRE(session.remove_asset(imported));
    CHECK_FALSE(session.selected());
    CHECK_FALSE(session.project()->find(imported));
    CHECK_FALSE(fs::exists(document));
    CHECK(fs::exists(temp.path / "art/hero.png"));
}
