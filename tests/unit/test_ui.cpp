#include <retroforge/engine/input_system.hpp>
#include <retroforge/engine/ui.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace retroforge::engine;
using retroforge::core::Color;
using retroforge::core::RectI;

namespace {

constexpr const char* document = R"({"screens": [
  {"name": "title", "elements": [
    {"type": "panel", "anchor": ["center", "center"], "size": [100, 60], "color": [10, 20, 30, 255]},
    {"type": "button", "id": "items", "size": [60, 9], "offset": [4, 4], "text": "Items", "target": "items"},
    {"type": "button", "id": "locked", "size": [60, 9], "offset": [4, 14], "enabled": false},
    {"type": "button", "id": "quit", "size": [60, 9], "offset": [4, 24], "text": "Quit"}
  ]},
  {"name": "items", "transition_ms": 100, "elements": [
    {"type": "list", "id": "bag", "size": [60, 16], "items": ["a", "b", "c"]},
    {"type": "button", "id": "return", "size": [60, 9], "offset": [0, 20], "back": true}
  ]}
]})";

Ui loaded()
{
    auto screens = parse_ui_screens(document);
    REQUIRE(screens);
    Ui ui;
    REQUIRE(ui.load(std::move(screens).value()));
    REQUIRE(ui.open("title"));
    return ui;
}

// One player in the menu context; press() is one simulation step.
struct Pad {
    InputSystem input;
    InputPlayerId player{input.add_player()};
    static constexpr DeviceId gamepad = 7;

    Pad()
    {
        input.connect(gamepad);
        REQUIRE(input.assign(gamepad, player));
        REQUIRE(input.assign(keyboard_device, player));
        REQUIRE(input.set_context(player, InputContext::menu));
    }

    std::optional<UiEvent> press(Ui& ui, Control control, DeviceId device)
    {
        input.control_down(device, control);
        auto event = ui.handle(*input.actions(player));
        input.control_up(device, control);
        input.end_step();
        return event;
    }
    std::optional<UiEvent> key(Ui& ui, Key value)
    {
        return press(ui, Control::of(value), keyboard_device);
    }
    std::optional<UiEvent> button(Ui& ui, GamepadButton value)
    {
        return press(ui, Control::of(value), gamepad);
    }
};

void finish_transition(Ui& ui) { ui.update(std::chrono::seconds(1)); }

} // namespace

TEST_CASE("UI keyboard navigation moves focus and changes screens", "[ui]")
{
    auto ui = loaded();
    Pad pad;
    REQUIRE(ui.focused() == "items");
    pad.key(ui, Key::down);
    REQUIRE(ui.focused() == "quit"); // The disabled button is skipped.
    pad.key(ui, Key::down);
    REQUIRE(ui.focused() == "items");

    const auto opened = pad.key(ui, Key::enter);
    REQUIRE(opened);
    REQUIRE(opened->element == "items");
    REQUIRE(ui.screen() == "items");
    REQUIRE(ui.in_transition());
    pad.key(ui, Key::down);
    REQUIRE(ui.selected("items", "bag") == 0); // Ignored during the fade.
    finish_transition(ui);

    pad.key(ui, Key::down);
    pad.key(ui, Key::down);
    REQUIRE(ui.selected("items", "bag") == 2);
    const auto chosen = pad.key(ui, Key::space);
    REQUIRE(chosen);
    REQUIRE(chosen->index == 2);
    pad.key(ui, Key::down);
    REQUIRE(ui.focused() == "return");
    REQUIRE(pad.key(ui, Key::enter));
    REQUIRE(ui.screen() == "title");
    REQUIRE(ui.focused() == "items");

    const auto closed = pad.key(ui, Key::escape);
    REQUIRE(closed);
    REQUIRE(closed->type == UiEvent::Type::closed);
    REQUIRE_FALSE(ui.is_open());
}

TEST_CASE("UI controller navigation matches the keyboard", "[ui]")
{
    auto ui = loaded();
    Pad pad;
    pad.button(ui, GamepadButton::dpad_right);
    REQUIRE(ui.focused() == "quit");
    pad.button(ui, GamepadButton::dpad_up);
    REQUIRE(pad.button(ui, GamepadButton::south));
    REQUIRE(ui.screen() == "items");
    finish_transition(ui);
    pad.button(ui, GamepadButton::dpad_down);
    REQUIRE(ui.selected("items", "bag") == 1);
    pad.button(ui, GamepadButton::east);
    REQUIRE(ui.screen() == "title");

    pad.input.axis_moved(Pad::gamepad, GamepadAxis::left_y, 1.0F);
    static_cast<void>(ui.handle(*pad.input.actions(pad.player)));
    REQUIRE(ui.focused() == "quit");
}

TEST_CASE("UI data changes keep focus and selection valid", "[ui]")
{
    auto ui = loaded();
    Pad pad;
    REQUIRE(ui.set_enabled("title", "items", false));
    REQUIRE(ui.focused() == "quit");
    REQUIRE(ui.change("items"));
    finish_transition(ui);
    pad.key(ui, Key::down);
    pad.key(ui, Key::down);
    REQUIRE(ui.set_items("items", "bag", {"only"}));
    REQUIRE(ui.selected("items", "bag") == 0);
    REQUIRE(ui.set_items("items", "bag", {}));
    REQUIRE_FALSE(pad.key(ui, Key::enter));
    REQUIRE_FALSE(ui.set_items("title", "quit", {}));
    REQUIRE_FALSE(ui.set_text("title", "missing", "x"));
    REQUIRE_FALSE(ui.open("missing"));
    ui.back(); // change() replaced the only screen.
    REQUIRE_FALSE(ui.is_open());
}

TEST_CASE("UI layout scales and anchors", "[ui]")
{
    auto ui = loaded();
    const auto normal = ui.quads({320, 180});
    REQUIRE(normal);
    REQUIRE(normal.value()[0].destination == RectI{110, 60, 100, 60});
    REQUIRE(normal.value()[1].destination == RectI{4, 4, 60, 9});

    REQUIRE(ui.set_scale(2));
    const auto doubled = ui.quads({320, 180});
    REQUIRE(doubled);
    REQUIRE(doubled.value()[0].destination == RectI{60, 30, 200, 120});
    REQUIRE(doubled.value()[1].destination == RectI{8, 8, 120, 18});
    REQUIRE_FALSE(ui.set_scale(0));
    REQUIRE_FALSE(ui.set_scale(9));
    REQUIRE_FALSE(ui.quads({0, 180}));
}

TEST_CASE("UI text, images and fades become quads", "[ui]")
{
    Ui ui;
    UiElement text{UiElementType::text};
    text.text = "I.";
    text.size = {0, 0};
    UiElement image{UiElementType::image};
    image.image = "flag";
    image.size = {16, 16};
    REQUIRE(ui.load({{"a", {text, image}, 100}}));
    REQUIRE(ui.open("a"));
    REQUIRE_FALSE(ui.quads({320, 180})); // No lookup for the image.

    const UiImageLookup images = [](std::string_view) {
        SpriteDrawCommand command;
        command.texture = {3};
        command.source = {16, 0, 16, 16};
        return std::optional<SpriteDrawCommand>{command};
    };
    const auto quads = ui.quads({320, 180}, images);
    REQUIRE(quads);
    // "I" has nine pixels and "." one; then the image and the fade.
    REQUIRE(quads.value().size() == 12);
    REQUIRE(quads.value()[10].sprite->source == RectI{16, 0, 16, 16});
    REQUIRE(quads.value()[11].color == Color{0, 0, 0, 255});
    ui.update(std::chrono::milliseconds(50));
    REQUIRE(ui.quads({320, 180}, images).value()[11].color.alpha == 127);
}

TEST_CASE("UI layouts are validated", "[ui]")
{
    REQUIRE_FALSE(parse_ui_screens("{"));
    REQUIRE_FALSE(parse_ui_screens(R"({"screens": [{"name": "a", "elements": [{"type": "x"}]}]})"));

    auto ui = loaded();
    UiElement button{UiElementType::button};
    button.size = {10, 10};
    REQUIRE_FALSE(ui.load({{"a", {button}}})); // No id.
    button.id = "go";
    button.target = "nowhere";
    REQUIRE_FALSE(ui.load({{"a", {button}}}));
    REQUIRE_FALSE(ui.load({{"a", {}}, {"a", {}}}));
    REQUIRE(ui.screen() == "title"); // Failures change nothing.
}

TEST_CASE("UI screens render through the pixel art renderer", "[ui][renderer]")
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    WindowSystem window;
    REQUIRE(window.initialize({"test", 320, 180, false, false}));
    PixelArtRenderer renderer;
    REQUIRE(renderer.initialize(window));
    REQUIRE(renderer.begin_frame());
    auto ui = loaded();
    const auto quads = ui.quads({320, 180});
    REQUIRE(quads);
    REQUIRE(draw_ui(renderer, quads.value(), 10));
    REQUIRE(renderer.present());

    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    REQUIRE(count == 1);
    SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(windows[0]), nullptr);
    SDL_free(windows);
    REQUIRE(frame != nullptr);
    Color pixel;
    REQUIRE(SDL_ReadSurfacePixel(frame, 200, 100, &pixel.red, &pixel.green, &pixel.blue,
                                 &pixel.alpha));
    SDL_DestroySurface(frame);
    REQUIRE(pixel == Color{10, 20, 30, 255});
}
