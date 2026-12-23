#include <retroforge/engine/input.hpp>

namespace retroforge::engine {
namespace {

struct Binding {
    Key key;
    Action action;
};

constexpr std::array bindings{
    Binding{Key::w, Action::move_up},       Binding{Key::up, Action::move_up},
    Binding{Key::s, Action::move_down},     Binding{Key::down, Action::move_down},
    Binding{Key::a, Action::move_left},     Binding{Key::left, Action::move_left},
    Binding{Key::d, Action::move_right},    Binding{Key::right, Action::move_right},
    Binding{Key::space, Action::confirm},   Binding{Key::enter, Action::confirm},
    Binding{Key::escape, Action::cancel}
};

} // namespace

void InputState::key_down(Key key) noexcept
{
    set_key(key, true);
}

void InputState::key_up(Key key) noexcept
{
    set_key(key, false);
}

void InputState::release_all() noexcept
{
    for (std::size_t index = 0; index < key_count; ++index) {
        set_key(static_cast<Key>(index), false);
    }
}

void InputState::end_step() noexcept
{
    pressed_.fill(false);
    released_.fill(false);
}

bool InputState::held(Action action) const noexcept
{
    for (const auto& binding : bindings) {
        if (binding.action == action && keys_[static_cast<std::size_t>(binding.key)]) {
            return true;
        }
    }
    return false;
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

void InputState::set_key(Key key, bool down) noexcept
{
    const auto key_index = static_cast<std::size_t>(key);
    if (key == Key::unknown || key_index >= key_count || keys_[key_index] == down) {
        return;
    }

    for (const auto& binding : bindings) {
        if (binding.key != key) {
            continue;
        }
        const bool was_held = held(binding.action);
        keys_[key_index] = down;
        const bool is_held = held(binding.action);
        const auto action_index = static_cast<std::size_t>(binding.action);
        if (!was_held && is_held) {
            pressed_[action_index] = true;
        } else if (was_held && !is_held) {
            released_[action_index] = true;
        }
        return; // Each key has one binding.
    }
}

} // namespace retroforge::engine
