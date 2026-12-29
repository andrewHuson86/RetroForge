#include <retroforge/engine/input_system.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

using namespace retroforge::engine;

namespace {

constexpr auto south = Control::of(GamepadButton::south);
constexpr auto west = Control::of(GamepadButton::west);

} // namespace

TEST_CASE("InputSystem maps keyboard and gamepads to separate players")
{
    InputSystem input;
    const auto first = input.add_player();
    const auto second = input.add_player();
    REQUIRE(input.assign(keyboard_device, first));
    input.connect(7);
    REQUIRE(input.assign(7, second));

    input.control_down(keyboard_device, Control::of(Key::w));
    input.control_down(7, south);
    input.axis_moved(7, GamepadAxis::left_x, -1.0F);

    REQUIRE(input.actions(first)->held(Action::move_up));
    REQUIRE_FALSE(input.actions(first)->held(Action::confirm));
    REQUIRE(input.actions(second)->held(Action::confirm));
    REQUIRE(input.actions(second)->held(Action::move_left));
    REQUIRE_FALSE(input.actions(second)->held(Action::move_up));
}

TEST_CASE("InputState turns stick movement into actions with hysteresis")
{
    InputState state;
    state.axis_moved(1, GamepadAxis::left_y, 0.45F);
    REQUIRE_FALSE(state.held(Action::move_down));
    state.axis_moved(1, GamepadAxis::left_y, 0.6F);
    REQUIRE(state.pressed(Action::move_down));
    state.axis_moved(1, GamepadAxis::left_y, 0.45F);
    REQUIRE(state.held(Action::move_down));
    state.axis_moved(1, GamepadAxis::left_y, -0.9F);
    REQUIRE(state.released(Action::move_down));
    REQUIRE(state.held(Action::move_up));
}

TEST_CASE("InputProfile reassigns controls per context and device kind")
{
    InputProfile profile{"Left handed"};
    REQUIRE(profile.reassign(InputContext::gameplay, Action::confirm, west));
    REQUIRE_FALSE(profile.bind(InputContext::count, west, Action::confirm));
    REQUIRE_FALSE(profile.bind(InputContext::menu, Control::of(Key::unknown), Action::confirm));

    InputSystem input;
    const auto player = input.add_player(profile);
    input.connect(7);
    REQUIRE(input.assign(7, player));
    REQUIRE(input.assign(keyboard_device, player));
    const auto& actions = *input.actions(player);

    input.control_down(7, south);
    REQUIRE_FALSE(actions.held(Action::confirm));
    input.control_down(7, west);
    REQUIRE(actions.held(Action::confirm));
    input.control_up(7, west);
    input.control_down(keyboard_device, Control::of(Key::space));
    REQUIRE(actions.held(Action::confirm));

    // Taking a control from another action leaves it with one action.
    REQUIRE(profile.bind(InputContext::gameplay, Control::of(Key::space), Action::cancel));
    REQUIRE(input.set_profile(player, profile));
    input.control_up(keyboard_device, Control::of(Key::space));
    input.control_down(keyboard_device, Control::of(Key::space));
    REQUIRE(actions.held(Action::cancel));
    REQUIRE_FALSE(actions.held(Action::confirm));
    REQUIRE(profile.unbind(InputContext::gameplay, Control::of(Key::space)));
    REQUIRE_FALSE(profile.unbind(InputContext::gameplay, Control::of(Key::space)));
}

TEST_CASE("InputSystem context change does not repeat a held control")
{
    InputSystem input;
    const auto player = input.add_player();
    REQUIRE(input.assign(keyboard_device, player));
    const auto enter = Control::of(Key::enter);
    input.control_down(keyboard_device, enter);
    input.end_step();

    REQUIRE(input.set_context(player, InputContext::menu));
    const auto& actions = *input.actions(player);
    REQUIRE(actions.released(Action::confirm));
    REQUIRE_FALSE(actions.held(Action::confirm));
    input.control_down(keyboard_device, enter); // Still the same press.
    REQUIRE_FALSE(actions.pressed(Action::confirm));
    input.control_up(keyboard_device, enter);
    input.control_down(keyboard_device, enter);
    REQUIRE(actions.pressed(Action::confirm));
}

TEST_CASE("InputSystem releases a disconnected device and restores its player")
{
    InputSystem input;
    const auto player = input.add_player();
    input.connect(7);
    REQUIRE(input.assign(7, player));
    input.control_down(7, south);
    input.end_step();

    REQUIRE(input.disconnect(7) == player);
    REQUIRE(input.actions(player)->released(Action::confirm));
    REQUIRE_FALSE(input.actions(player)->held(Action::confirm));
    REQUIRE(input.device_lost(player));
    REQUIRE_FALSE(input.connected(7));
    REQUIRE_FALSE(input.assign(7, player));

    REQUIRE(input.connect(8) == player);
    REQUIRE_FALSE(input.device_lost(player));
    REQUIRE_FALSE(input.disconnect(keyboard_device));
}

TEST_CASE("InputSystem moves devices between players and frees them on removal")
{
    InputSystem input;
    const auto first = input.add_player();
    const auto second = input.add_player();
    input.connect(7);
    REQUIRE(input.assign(7, first));
    input.control_down(7, south);
    REQUIRE(input.assign(7, second));
    REQUIRE_FALSE(input.actions(first)->held(Action::confirm));
    REQUIRE(input.remove_player(second));
    REQUIRE_FALSE(input.player_of(7));
    REQUIRE(input.actions(second) == nullptr);
    REQUIRE_FALSE(input.remove_player(second));
}

TEST_CASE("WindowSystem reports gamepad connection, input and disconnection")
{
    REQUIRE(SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"));
    WindowSystem window;
    REQUIRE(window.initialize());
    static_cast<void>(window.poll_events());

    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&description);
    REQUIRE(id != 0);

    const auto saw = [&](WindowEventType type) {
        for (const auto& event : window.poll_events()) {
            if (event.type == type && event.device == id) {
                return true;
            }
        }
        return false;
    };
    REQUIRE(saw(WindowEventType::gamepad_connected));

    SDL_Joystick* joystick = SDL_OpenJoystick(id);
    REQUIRE(joystick != nullptr);
    REQUIRE(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true));
    SDL_UpdateJoysticks();
    REQUIRE(saw(WindowEventType::gamepad_button_pressed));
    SDL_CloseJoystick(joystick);

    REQUIRE(SDL_DetachVirtualJoystick(id));
    REQUIRE(saw(WindowEventType::gamepad_disconnected));
}
