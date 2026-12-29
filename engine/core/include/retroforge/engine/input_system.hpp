#pragma once

#include <retroforge/core/result.hpp>
#include <retroforge/engine/input.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace retroforge::engine {

// A player's named, reassignable bindings for every input context.
class InputProfile {
public:
    explicit InputProfile(std::string name = "Default");

    [[nodiscard]] const std::string& name() const noexcept;
    [[nodiscard]] std::span<const Binding> bindings(InputContext context) const noexcept;

    // Gives the control to the action. It is taken from any other action in the
    // same context; the action keeps its other controls.
    [[nodiscard]] core::Result<void> bind(InputContext context, Control control, Action action);
    // As bind, but also removes the action's other controls on the same kind of
    // device (keyboard or gamepad).
    [[nodiscard]] core::Result<void> reassign(InputContext context, Action action, Control control);
    [[nodiscard]] core::Result<void> unbind(InputContext context, Control control);

private:
    std::string name_;
    std::array<std::vector<Binding>, static_cast<std::size_t>(InputContext::count)> contexts_;
};

using InputPlayerId = std::uint32_t;

// Routes devices to players. It knows nothing about characters: gameplay reads
// a player's abstract actions and decides what they control.
class InputSystem {
public:
    // The keyboard is always connected; it starts unassigned.
    InputSystem();

    [[nodiscard]] InputPlayerId add_player(InputProfile profile = InputProfile{});
    [[nodiscard]] core::Result<void> remove_player(InputPlayerId player);

    // A new gamepad goes to the first player that lost one, if any.
    // Returns the device's player.
    std::optional<InputPlayerId> connect(DeviceId device);
    // Releases what the device held. Returns the player that lost it.
    std::optional<InputPlayerId> disconnect(DeviceId device);
    [[nodiscard]] bool connected(DeviceId device) const noexcept;
    // True from a disconnection until the player is given another gamepad.
    [[nodiscard]] bool device_lost(InputPlayerId player) const noexcept;

    // Takes the device from its current player, if any. A player can have several.
    [[nodiscard]] core::Result<void> assign(DeviceId device, InputPlayerId player);
    [[nodiscard]] std::optional<InputPlayerId> player_of(DeviceId device) const noexcept;

    [[nodiscard]] core::Result<void> set_profile(InputPlayerId player, InputProfile profile);
    [[nodiscard]] core::Result<void> set_context(InputPlayerId player, InputContext context);

    // Input from unknown or unassigned devices is ignored.
    void control_down(DeviceId device, Control control);
    void control_up(DeviceId device, Control control) noexcept;
    void axis_moved(DeviceId device, GamepadAxis axis, float value);
    void release_all() noexcept;
    void end_step() noexcept;

    // The player's actions, or null for an unknown player. Valid until the
    // player is removed.
    [[nodiscard]] const InputState* actions(InputPlayerId player) const noexcept;

private:
    struct Player {
        InputProfile profile;
        InputContext context{InputContext::gameplay};
        InputState state;
        bool lost{};
    };

    [[nodiscard]] Player* owner(DeviceId device) noexcept;

    std::map<InputPlayerId, Player> players_;
    std::map<DeviceId, std::optional<InputPlayerId>> devices_;
    InputPlayerId next_player_{1};
};

} // namespace retroforge::engine
