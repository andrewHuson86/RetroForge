#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace retroforge::engine {

enum class Key {
    unknown,
    w, a, s, d,
    up, down, left, right,
    space, enter, escape, f11,
    b, c, e, f, g, h, i, j, k, l, m, n, o, p, q, r, t, u, v, x, y, z,
    tab,
    count
};

enum class GamepadButton {
    south, east, west, north,
    back, start,
    left_shoulder, right_shoulder,
    dpad_up, dpad_down, dpad_left, dpad_right,
    count
};

enum class GamepadAxis { left_x, left_y, right_x, right_y, count };

enum class Action {
    move_up, move_down, move_left, move_right,
    confirm, cancel,
    switch_character,
    count
};

enum class InputContext { gameplay, menu, count };

// Identifies a physical device. Gamepad IDs are never zero.
using DeviceId = std::uint32_t;
inline constexpr DeviceId keyboard_device = 0;

enum class ControlType { key, button, axis_negative, axis_positive };

// One digital input of a device. A stick direction counts as one.
struct Control {
    ControlType type{ControlType::key};
    int code{};

    [[nodiscard]] static constexpr Control of(Key key) noexcept
    {
        return {ControlType::key, static_cast<int>(key)};
    }
    [[nodiscard]] static constexpr Control of(GamepadButton button) noexcept
    {
        return {ControlType::button, static_cast<int>(button)};
    }
    [[nodiscard]] static constexpr Control negative(GamepadAxis axis) noexcept
    {
        return {ControlType::axis_negative, static_cast<int>(axis)};
    }
    [[nodiscard]] static constexpr Control positive(GamepadAxis axis) noexcept
    {
        return {ControlType::axis_positive, static_cast<int>(axis)};
    }

    [[nodiscard]] bool valid() const noexcept;
    friend bool operator==(const Control&, const Control&) = default;
};

struct Binding {
    Control control;
    Action action{Action::confirm};
};

[[nodiscard]] std::span<const Binding> default_bindings(InputContext context) noexcept;

// A stick direction goes down at the first value and up below the second.
inline constexpr float axis_press_threshold = 0.5F;
inline constexpr float axis_release_threshold = 0.4F;

// Device state mapped to actions through bindings. "Pressed" and "released"
// stay set until end_step(), which the game loop calls after each simulation
// step. A control can be bound to one action.
class InputState {
public:
    InputState(); // Default gameplay bindings.

    // Releases every action. Controls that are down count again only after
    // they have been released, so a held button does not act twice.
    void set_bindings(std::span<const Binding> bindings);

    void control_down(DeviceId device, Control control);
    void control_up(DeviceId device, Control control) noexcept;
    // value is in [-1, 1].
    void axis_moved(DeviceId device, GamepadAxis axis, float value);
    void key_down(Key key);
    void key_up(Key key) noexcept;
    void release_device(DeviceId device) noexcept;
    void release_all() noexcept;
    void end_step() noexcept;

    [[nodiscard]] bool held(Action action) const noexcept;
    [[nodiscard]] bool pressed(Action action) const noexcept;
    [[nodiscard]] bool released(Action action) const noexcept;

private:
    static constexpr std::size_t action_count = static_cast<std::size_t>(Action::count);

    struct Down {
        DeviceId device{};
        Control control;
        bool suppressed{};
    };

    std::vector<Binding> bindings_;
    std::vector<Down> down_;
    std::array<bool, action_count> pressed_{};
    std::array<bool, action_count> released_{};
};

} // namespace retroforge::engine
