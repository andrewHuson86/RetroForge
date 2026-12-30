// Phase 16.3: standard menus, using the shipped layout.
#include <retroforge/engine/input_system.hpp>
#include <retroforge/engine/menus.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fstream>
#include <iterator>

using namespace retroforge::engine;

namespace {

using Type = MenuRequest::Type;

struct Fixture {
    Ui ui;
    StandardMenus menus{ui};

    Fixture()
    {
        std::ifstream file(std::string{RETROFORGE_RUNTIME_ASSETS_DIR} + "/demo_ui.json");
        const std::string document{std::istreambuf_iterator<char>(file), {}};
        auto screens = parse_ui_screens(document);
        REQUIRE(screens);
        REQUIRE(ui.load(std::move(screens).value()));
        auto settings = parse_menu_settings(document);
        REQUIRE(settings);
        REQUIRE(menus.set_settings(std::move(settings).value()));
        menus.set_slots({"", "", ""});
    }

    void open(const char* screen)
    {
        ui.close();
        REQUIRE(ui.open(screen));
        menus.refresh();
    }

    std::optional<MenuRequest> press(Control control)
    {
        ui.update(std::chrono::seconds(1));
        InputSystem input;
        const auto player = input.add_player();
        const DeviceId device = control.type == ControlType::key ? keyboard_device : 1;
        if (device != keyboard_device) input.connect(device);
        REQUIRE(input.assign(device, player));
        REQUIRE(input.set_context(player, InputContext::menu));
        input.control_down(device, control);
        std::optional<MenuRequest> request;
        if (const auto event = ui.handle(*input.actions(player))) request = menus.handle(*event);
        menus.refresh();
        return request;
    }

    std::optional<MenuRequest> key(Key value) { return press(Control::of(value)); }

    std::optional<MenuRequest> choose(const char* id)
    {
        for (int step = 0; step < 10 && ui.focused() != id; ++step) key(Key::down);
        REQUIRE(ui.focused() == id);
        return key(Key::enter);
    }
};

} // namespace

TEST_CASE("title menu starts a game and navigates", "[menus]")
{
    Fixture f;
    f.open("title");
    CHECK_FALSE(f.key(Key::escape));
    CHECK(f.ui.screen() == "title");
    f.key(Key::down);
    CHECK(f.ui.take_sound() == "menu_move");
    CHECK(f.ui.take_sound().empty());
    CHECK(f.ui.focused() == "load"); // Continue is disabled without a save.

    f.choose("credits");
    CHECK(f.ui.screen() == "credits");
    CHECK(f.ui.take_sound() == "menu_select");
    f.key(Key::escape);
    CHECK(f.ui.screen() == "title");
    CHECK(f.ui.take_sound() == "menu_back");

    const auto quit = f.choose("quit");
    REQUIRE(quit);
    CHECK(quit->type == Type::quit);
    const auto started = f.choose("new_game");
    REQUIRE(started);
    CHECK(started->type == Type::new_game);
    CHECK_FALSE(f.ui.is_open());
}

TEST_CASE("save slots can be saved, continued and loaded", "[menus]")
{
    Fixture f;
    f.open("load");
    CHECK_FALSE(f.key(Key::enter));
    CHECK(f.ui.screen() == "load"); // An empty slot is refused.

    f.open("save");
    f.key(Key::down);
    const auto saved = f.key(Key::enter);
    REQUIRE(saved);
    CHECK(saved->type == Type::save_game);
    CHECK(saved->slot == 1);
    CHECK(f.ui.screen() == "save");

    f.menus.set_slots({"", "Town", ""});
    f.open("title");
    const auto continued = f.choose("continue");
    REQUIRE(continued);
    CHECK(continued->type == Type::continue_game);

    f.open("load");
    f.key(Key::down);
    const auto loaded = f.key(Key::enter);
    REQUIRE(loaded);
    CHECK(loaded->type == Type::load_game);
    CHECK(loaded->slot == 1);
    CHECK_FALSE(f.ui.is_open());
}

TEST_CASE("pause and game over menus work with a controller", "[menus]")
{
    Fixture f;
    f.open("pause");
    const auto resumed = f.press(Control::of(GamepadButton::east));
    REQUIRE(resumed);
    CHECK(resumed->type == Type::resume);

    f.open("pause");
    const auto title = f.choose("quit_title");
    REQUIRE(title);
    CHECK(title->type == Type::quit_to_title);
    CHECK(f.ui.screen() == "title");
    CHECK(f.ui.in_transition());

    f.open("game_over");
    f.press(Control::of(GamepadButton::dpad_up));
    CHECK(f.ui.focused() == "new_game"); // No wrap; continue is disabled.
    CHECK(f.ui.take_sound().empty());
    f.press(Control::of(GamepadButton::east));
    CHECK(f.ui.screen() == "game_over");
    const auto again = f.press(Control::of(GamepadButton::south));
    REQUIRE(again);
    CHECK(again->type == Type::new_game);
}

TEST_CASE("settings cycle and persist", "[menus]")
{
    Fixture f;
    f.open("settings");
    CHECK(f.menus.value("difficulty") == "Normal");
    const auto changed = f.key(Key::enter);
    REQUIRE(changed);
    CHECK(changed->type == Type::setting_changed);
    CHECK(changed->setting == "difficulty");
    CHECK(changed->value == "Hard");

    Fixture other;
    REQUIRE(other.menus.restore_settings(f.menus.serialize_settings()));
    CHECK(other.menus.value("difficulty") == "Hard");
    CHECK_FALSE(other.menus.restore_settings("{}"));
    REQUIRE(other.menus.restore_settings(
        R"({"format_version":1,"values":{"difficulty":"Gone","old":"x"}})"));
    CHECK(other.menus.value("difficulty") == "Hard");

    CHECK_FALSE(other.menus.set_settings({{"a", "A", {}, 0}}));
    CHECK_FALSE(parse_menu_settings(
        R"({"settings":[{"id":"a","label":"A","values":["x"],"default":"y"}]})"));
}

TEST_CASE("a refused load is not reported again on reopening", "[menus]")
{
    Fixture f;
    // Whether the status text is empty, compared through the quads it adds.
    const auto blank = [&f] {
        f.ui.update(std::chrono::seconds(1));
        Ui copy = f.ui;
        REQUIRE(copy.set_text("load", "status", ""));
        return copy.quads({320, 180}).value().size() == f.ui.quads({320, 180}).value().size();
    };

    f.open("title");
    f.choose("load");
    f.key(Key::enter);
    REQUIRE_FALSE(blank());
    f.key(Key::escape); // Cancel raises no event.
    REQUIRE(f.ui.screen() == "title");
    f.choose("load");
    CHECK(blank());

    // Closed by the game rather than by the player.
    f.key(Key::enter);
    f.ui.close();
    f.menus.refresh();
    f.open("load");
    CHECK(blank());
}
