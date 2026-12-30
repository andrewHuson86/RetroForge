#include <retroforge/engine/input.hpp>

#include <algorithm>

namespace retroforge::engine {
namespace {

constexpr Binding bind(Key key, Action action) { return {Control::of(key), action}; }
constexpr Binding bind(GamepadButton button, Action action) { return {Control::of(button), action}; }

// Menus and gameplay differ only in the gamepad's cancel button.
constexpr std::array<Binding, 23> make_bindings(GamepadButton cancel)
{
    return {
        bind(Key::w, Action::move_up),       bind(Key::up, Action::move_up),
        bind(Key::s, Action::move_down),     bind(Key::down, Action::move_down),
        bind(Key::a, Action::move_left),     bind(Key::left, Action::move_left),
        bind(Key::d, Action::move_right),    bind(Key::right, Action::move_right),
        bind(Key::space, Action::confirm),   bind(Key::enter, Action::confirm),
        bind(Key::escape, Action::cancel),
        bind(GamepadButton::dpad_up, Action::move_up),
        bind(GamepadButton::dpad_down, Action::move_down),
        bind(GamepadButton::dpad_left, Action::move_left),
        bind(GamepadButton::dpad_right, Action::move_right),
        Binding{Control::negative(GamepadAxis::left_y), Action::move_up},
        Binding{Control::positive(GamepadAxis::left_y), Action::move_down},
        Binding{Control::negative(GamepadAxis::left_x), Action::move_left},
        Binding{Control::positive(GamepadAxis::left_x), Action::move_right},
        bind(GamepadButton::south, Action::confirm),
        bind(cancel, Action::cancel),
        bind(Key::tab, Action::switch_character),
        bind(GamepadButton::north, Action::switch_character)
    };
}

constexpr auto gameplay_bindings = make_bindings(GamepadButton::back);
constexpr auto menu_bindings = make_bindings(GamepadButton::east);

} // namespace

bool Control::valid() const noexcept
{
    switch (type) {
    case ControlType::key:
        return code > static_cast<int>(Key::unknown) && code < static_cast<int>(Key::count);
    case ControlType::button:
        return code >= 0 && code < static_cast<int>(GamepadButton::count);
    case ControlType::axis_negative:
    case ControlType::axis_positive:
        return code >= 0 && code < static_cast<int>(GamepadAxis::count);
    }
    return false;
}

std::span<const Binding> default_bindings(InputContext context) noexcept
{
    if (context == InputContext::menu) {
        return menu_bindings;
    }
    return gameplay_bindings;
}

InputState::InputState()
    : bindings_(gameplay_bindings.begin(), gameplay_bindings.end())
{
}

void InputState::set_bindings(std::span<const Binding> bindings)
{
    std::vector<Binding> next(bindings.begin(), bindings.end());
    for (std::size_t index = 0; index < action_count; ++index) {
        if (held(static_cast<Action>(index))) {
            released_[index] = true;
        }
    }
    for (auto& down : down_) {
        down.suppressed = true;
    }
    bindings_ = std::move(next);
}

void InputState::control_down(DeviceId device, Control control)
{
    const bool known = std::ranges::any_of(down_, [&](const Down& down) {
        return down.device == device && down.control == control;
    });
    if (known || !control.valid()) {
        return;
    }
    const auto binding = std::ranges::find(bindings_, control, &Binding::control);
    const bool bound = binding != bindings_.end();
    const bool was_held = bound && held(binding->action);
    down_.push_back({device, control, false});
    if (bound && !was_held) {
        pressed_[static_cast<std::size_t>(binding->action)] = true;
    }
}

void InputState::control_up(DeviceId device, Control control) noexcept
{
    const auto found = std::ranges::find_if(down_, [&](const Down& down) {
        return down.device == device && down.control == control;
    });
    if (found == down_.end()) {
        return;
    }
    const bool suppressed = found->suppressed;
    down_.erase(found);
    const auto binding = std::ranges::find(bindings_, control, &Binding::control);
    if (!suppressed && binding != bindings_.end() && !held(binding->action)) {
        released_[static_cast<std::size_t>(binding->action)] = true;
    }
}

void InputState::axis_moved(DeviceId device, GamepadAxis axis, float value)
{
    const auto apply = [&](Control control, float amount) {
        if (amount >= axis_press_threshold) {
            control_down(device, control);
        } else if (amount < axis_release_threshold) {
            control_up(device, control);
        }
    };
    apply(Control::negative(axis), -value);
    apply(Control::positive(axis), value);
}

void InputState::key_down(Key key)
{
    control_down(keyboard_device, Control::of(key));
}

void InputState::key_up(Key key) noexcept
{
    control_up(keyboard_device, Control::of(key));
}

void InputState::release_device(DeviceId device) noexcept
{
    for (std::size_t index = 0; index < down_.size();) {
        if (down_[index].device == device) {
            control_up(device, down_[index].control); // Erases this entry.
        } else {
            ++index;
        }
    }
}

void InputState::release_all() noexcept
{
    while (!down_.empty()) {
        control_up(down_.back().device, down_.back().control);
    }
}

void InputState::end_step() noexcept
{
    pressed_.fill(false);
    released_.fill(false);
}

bool InputState::held(Action action) const noexcept
{
    return std::ranges::any_of(down_, [&](const Down& down) {
        const auto binding = std::ranges::find(bindings_, down.control, &Binding::control);
        return !down.suppressed && binding != bindings_.end() && binding->action == action;
    });
}

bool InputState::pressed(Action action) const noexcept
{
    const auto index = static_cast<std::size_t>(action);
    return index < action_count && pressed_[index];
}

bool InputState::released(Action action) const noexcept
{
    const auto index = static_cast<std::size_t>(action);
    return index < action_count && released_[index];
}

} // namespace retroforge::engine
