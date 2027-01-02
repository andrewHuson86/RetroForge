#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/core/identifiers.hpp>
#include <retroforge/editor/asset_operations.hpp>
#include <retroforge/editor/session.hpp>
#include <retroforge/editor/widgets.hpp>
#include <retroforge/engine/animation.hpp>

using namespace retroforge;
namespace fs = std::filesystem;

namespace {
struct TempProject {
    fs::path path = fs::temp_directory_path() /
        ("retroforge-widgets-" + core::AssetId::generate().value().to_string());
    TempProject() { fs::copy(RETROFORGE_SAMPLES_DIR, path, fs::copy_options::recursive); }
    ~TempProject() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};
const auto sprite = core::AssetId::parse("00000000-0000-4000-9000-000000000010").value();
const auto tile = core::AssetId::parse("00000000-0000-4000-9000-000000000020").value();
} // namespace

TEST_CASE("widget selections and references resolve", "[editor][widgets]") {
    const auto opened = editor::Project::open(RETROFORGE_SAMPLES_DIR);
    REQUIRE(opened);
    const auto& project = opened.value();

    const auto sprites = editor::asset_choices(project, core::AssetKind::sprite, "grass");
    REQUIRE(sprites.size() == 1);
    CHECK(sprites[0].id == sprite);
    CHECK(editor::asset_choices(project, core::AssetKind::event_definition).empty());

    const auto references = editor::reference_list(project, *project.find(tile));
    REQUIRE(references.size() == 1);
    CHECK(references[0].id == sprite);
    CHECK(references[0].role == "sprite");
    CHECK(references[0].state == editor::ReferenceState::resolved);
    CHECK(editor::resolve_reference(project, sprite, core::AssetKind::tile).state ==
          editor::ReferenceState::wrong_kind);
    CHECK(editor::resolve_reference(project, core::AssetId::generate().value()).state ==
          editor::ReferenceState::missing);

    const auto layout = editor::sprite_layout(project, sprite);
    REQUIRE(layout);
    CHECK(layout->width > 0);
    CHECK_FALSE(editor::sprite_layout(project, tile));

    CHECK(editor::is_project_folder(RETROFORGE_SAMPLES_DIR));
    CHECK_FALSE(editor::is_project_folder(""));
    CHECK(editor::issue_text(&project, {core::ValidationSeverity::warning, "a.code", "Message.",
        sprite, "", "", ""}) == "warning  tiles/grass.sprite.json  a.code: Message.");
}

TEST_CASE("image previews resolve the file and the sprite region", "[editor][widgets]") {
    TempProject temp;
    const auto texture = core::AssetId::parse("00000000-0000-4000-9000-000000000001").value();
    const auto document = temp.path / "tiles/tileset.texture.json";
    const auto path_of = [&](core::AssetId id) {
        const auto opened = editor::Project::open(temp.path);
        REQUIRE(opened);
        return editor::preview_image_path(opened.value(), id);
    };
    CHECK(path_of(sprite).error().code == "image_not_set");
    CHECK(path_of(tile).error().code == "texture_not_found");

    std::ifstream input(document);
    std::string text{std::istreambuf_iterator<char>(input), {}};
    input.close();
    const auto at = text.find("\"dependencies\"");
    REQUIRE(at != std::string::npos);
    text.insert(at, "\"texture\": {\"file\": \"tiles/tileset.png\"}, ");
    std::ofstream(document) << text;
    CHECK(path_of(sprite).error().code == "image_not_found");

    std::ofstream(temp.path / "tiles/tileset.png") << "not decoded here";
    REQUIRE(path_of(sprite));
    CHECK(path_of(sprite).value() == temp.path / "tiles/tileset.png");
    CHECK(path_of(texture).value() == temp.path / "tiles/tileset.png");

    core::SpriteData data;
    const auto whole = editor::image_region(data, 32, 16);
    REQUIRE(whole);
    CHECK(whole->width == 32);
    CHECK(whole->u1 == 1);

    data.source = {16, 0, 16, 16};
    data.flip_horizontal = true;
    const auto flipped = editor::image_region(data, 32, 16);
    REQUIRE(flipped);
    CHECK(flipped->u0 == 1);
    CHECK(flipped->u1 == 0.5f);
    CHECK_FALSE(editor::image_region(data, 31, 16));
    CHECK_FALSE(editor::image_region(data, 0, 0));
}

TEST_CASE("numeric, enumeration and color values persist", "[editor][widgets]") {
    TempProject temp;
    editor::Session session;
    REQUIRE(session.open(temp.path));
    session.select(tile);

    REQUIRE(session.set_value("/asset/tile/movement/speed_scale", "0.5"));
    REQUIRE(session.set_value("/asset/tile/layer", "\"decoration\""));
    const core::Color color{1, 2, 3, 4};
    REQUIRE(session.set_value("/asset/tile/visual/tint", editor::color_value(color)));
    REQUIRE(session.save_all());

    editor::Session reopened;
    REQUIRE(reopened.open(temp.path));
    reopened.select(tile);
    const auto& entry = *reopened.selected();
    CHECK(editor::read_value(entry, "/asset/tile/movement/speed_scale").value() == "0.5");
    CHECK(editor::read_value(entry, "/asset/tile/layer").value() == "\"decoration\"");
    const auto read = editor::read_color(entry, "/asset/tile/visual/tint");
    REQUIRE(read);
    CHECK(read.value() == color);

    REQUIRE(session.undo());
    CHECK(editor::read_color(*session.selected(), "/asset/tile/visual/tint").value() ==
          core::Color{255, 255, 255, 255});
}

TEST_CASE("invalid widget values are reported and change nothing", "[editor][widgets]") {
    TempProject temp;
    editor::Session session;
    REQUIRE(session.open(temp.path));
    session.select(tile);
    const auto before = session.selected()->text;

    CHECK_FALSE(session.set_value("/asset/tile/layer", "\"roof\""));
    CHECK_FALSE(session.set_value("/asset/tile/movement/speed_scale", "\"fast\""));
    CHECK_FALSE(session.set_value("/asset/tile/visual/tint/red", "256"));
    CHECK_FALSE(session.set_value("/asset/tile/missing", "1"));
    CHECK_FALSE(session.set_value("not a pointer", "1"));
    CHECK_FALSE(session.set_value("/asset/tile/layer", "{"));
    CHECK_FALSE(session.set_value("/asset/id", "\"00000000-0000-4000-9000-0000000000ff\""));
    CHECK_FALSE(editor::read_color(*session.selected(), "/asset/tile/layer"));

    CHECK(session.selected()->text == before);
    CHECK_FALSE(session.history().can_undo());
    CHECK_FALSE(session.log().entries().empty());
}

TEST_CASE("the sample animation plays over resolvable sprites", "[editor][widgets]") {
    TempProject temp;
    fs::copy_file(fs::path(RETROFORGE_SOURCE_DIR) / "tests/data/terrain_blink.animation.json",
                  temp.path / "terrain_blink.animation.json");
    const auto opened = editor::Project::open(temp.path);
    REQUIRE(opened);
    const auto& project = opened.value();
    const auto id = core::AssetId::parse("00000000-0000-4000-9000-0000000000a0").value();
    REQUIRE(project.find(id));
    const auto animation = std::dynamic_pointer_cast<const core::AnimationDefinition>(
        project.find(id)->definition);
    REQUIRE(animation);

    engine::AnimationController player;
    REQUIRE(player.change(animation));
    CHECK(player.sprite_id() == sprite);
    (void)player.update(std::chrono::milliseconds{500});
    REQUIRE(player.sprite_id());
    CHECK(*player.sprite_id() != sprite);
    CHECK(editor::sprite_layout(project, *player.sprite_id()));
    CHECK(project.issues().empty());
}

TEST_CASE("the editor reports the same findings as asset operations", "[editor][widgets]") {
    TempProject temp;
    editor::Session session;
    REQUIRE(session.open(temp.path));
    CHECK(session.project()->issues().empty());
    session.select(tile);

    // Only the typed reference validator sees a dependency on the wrong kind.
    REQUIRE(session.set_value("/asset/dependencies/0/asset_id",
                              "\"00000000-0000-4000-9000-000000000021\""));
    const auto shown = session.project()->issues();
    CHECK(shown.has_errors());
    REQUIRE(session.save_all());

    const auto operations = editor::AssetOperations::open(temp.path);
    REQUIRE(operations);
    CHECK(shown.messages() == operations.value().validate().messages());
}

TEST_CASE("kind filter and duplicate groups", "[editor][widgets]") {
    const TempProject temp;
    // A copy of the grass sprite under another ID is a duplicate by name and content.
    const auto copy_id = core::AssetId::generate().value();
    std::ifstream file(temp.path / "tiles" / "grass.sprite.json", std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(file), {}};
    const auto at = text.find(sprite.to_string());
    REQUIRE(at != std::string::npos);
    text.replace(at, sprite.to_string().size(), copy_id.to_string());
    std::ofstream(temp.path / "tiles" / "grass_copy.sprite.json", std::ios::binary) << text;

    auto opened = editor::Project::open(temp.path);
    REQUIRE(opened);
    auto& project = opened.value();

    const auto kinds = editor::asset_kinds(project);
    CHECK(std::is_sorted(kinds.begin(), kinds.end()));
    CHECK(std::adjacent_find(kinds.begin(), kinds.end()) == kinds.end());
    CHECK(std::count(kinds.begin(), kinds.end(), core::AssetKind::sprite) == 1);
    CHECK(std::count(kinds.begin(), kinds.end(), core::AssetKind::event_definition) == 0);

    // Only the groups holding the copy, whatever else the samples hold.
    const auto copy_groups = [&] {
        auto found = editor::duplicate_groups(project);
        std::erase_if(found, [&](const editor::DuplicateGroup& group) {
            return std::find(group.ids.begin(), group.ids.end(), copy_id) == group.ids.end();
        });
        return found;
    };
    const auto groups = copy_groups();
    REQUIRE(groups.size() == 2);
    CHECK_FALSE(groups[0].same_content);
    CHECK(groups[1].same_content);
    CHECK(editor::duplicate_choices(project, groups[0]).size() == 2);
    // One matching member shows the whole group.
    CHECK(editor::duplicate_choices(project, groups[0], std::nullopt, "grass_copy").size() == 2);
    CHECK(editor::duplicate_choices(project, groups[0], core::AssetKind::sprite).size() == 2);
    CHECK(editor::duplicate_choices(project, groups[0], core::AssetKind::tile).empty());
    CHECK(editor::duplicate_choices(project, groups[0], std::nullopt, "mud").empty());

    // Unsaved edits count.
    const auto renamed = project.with_field(copy_id, editor::AssetField::display_name, "Other");
    REQUIRE(renamed);
    REQUIRE(project.replace_text(copy_id, renamed.value()));
    const auto after = copy_groups();
    REQUIRE(after.size() == 1);
    CHECK(after[0].same_content);
}

TEST_CASE("dependents are listed as asset operations reports them", "[editor][widgets]") {
    const auto opened = editor::Project::open(RETROFORGE_SAMPLES_DIR);
    REQUIRE(opened);
    const auto& project = opened.value();
    const auto operations = editor::AssetOperations::open(RETROFORGE_SAMPLES_DIR);
    REQUIRE(operations);

    for (const auto& entry : project.assets()) {
        const auto info = operations.value().read(entry.definition->id());
        REQUIRE(info);
        std::vector<core::AssetId> listed;
        for (const auto& dependent : editor::dependent_list(project, entry))
            listed.push_back(dependent.id);
        std::sort(listed.begin(), listed.end());
        CHECK(listed == info.value().dependents);
    }

    const auto users = editor::dependent_list(project, *project.find(sprite));
    REQUIRE(users.size() == 1);
    CHECK(users[0].role == "sprite");
    CHECK(users[0].state == editor::ReferenceState::resolved);
}
