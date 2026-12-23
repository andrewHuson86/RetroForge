#pragma once

#include <array>
#include <cstddef>

namespace retroforge::engine {

enum class Key {
    unknown,
    w, a, s, d,
    up, down, left, right,
    space, enter, escape, f11,
    count
};

enum class Action {
    move_up, move_down, move_left, move_right,
    confirm, cancel,
    count
};

// Keyboard state mapped to actions through fixed default bindings.
// "Pressed" and "released" stay set until end_step(), which the game loop calls
// after each simulation step.
class InputState {
public:
    void key_down(Key key) noexcept;
    void key_up(Key key) noexcept;
    void release_all() noexcept;
    void end_step() noexcept;

    [[nodiscard]] bool held(Action action) const noexcept;
    [[nodiscard]] bool pressed(Action action) const noexcept;
    [[nodiscard]] bool released(Action action) const noexcept;

private:
    static constexpr std::size_t key_count = static_cast<std::size_t>(Key::count);
    static constexpr std::size_t action_count = static_cast<std::size_t>(Action::count);

    void set_key(Key key, bool down) noexcept;

    std::array<bool, key_count> keys_{};
    std::array<bool, action_count> pressed_{};
    std::array<bool, action_count> released_{};
};

} // namespace retroforge::engine
