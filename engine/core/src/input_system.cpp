#include <retroforge/engine/input_system.hpp>

#include <utility>

namespace retroforge::engine {
namespace {

core::Result<void> invalid(const char* code, const char* message)
{
    return core::Result<void>::failure({core::ErrorCategory::invalid_argument, code, message});
}

core::Result<void> unknown_player()
{
    return core::Result<void>::failure(
        {core::ErrorCategory::not_found, "input.player.unknown", "Input player does not exist."});
}

bool known(InputContext context) noexcept
{
    return static_cast<std::size_t>(context) < static_cast<std::size_t>(InputContext::count);
}

} // namespace

InputProfile::InputProfile(std::string name)
    : name_(std::move(name))
{
    for (std::size_t index = 0; index < contexts_.size(); ++index) {
        const auto defaults = default_bindings(static_cast<InputContext>(index));
        contexts_[index].assign(defaults.begin(), defaults.end());
    }
}

const std::string& InputProfile::name() const noexcept
{
    return name_;
}

std::span<const Binding> InputProfile::bindings(InputContext context) const noexcept
{
    if (!known(context)) {
        return {};
    }
    return contexts_[static_cast<std::size_t>(context)];
}

core::Result<void> InputProfile::bind(InputContext context, Control control, Action action)
{
    if (!known(context) || !control.valid() ||
        static_cast<std::size_t>(action) >= static_cast<std::size_t>(Action::count)) {
        return invalid("input.binding.invalid", "Unknown context, control or action.");
    }
    auto& bindings = contexts_[static_cast<std::size_t>(context)];
    std::erase_if(bindings, [&](const Binding& binding) { return binding.control == control; });
    bindings.push_back({control, action});
    return core::Result<void>::success();
}

core::Result<void> InputProfile::reassign(InputContext context, Action action, Control control)
{
    const auto result = bind(context, control, action);
    if (!result) {
        return result;
    }
    const bool keyboard = control.type == ControlType::key;
    std::erase_if(contexts_[static_cast<std::size_t>(context)], [&](const Binding& binding) {
        return binding.action == action && !(binding.control == control) &&
               (binding.control.type == ControlType::key) == keyboard;
    });
    return result;
}

core::Result<void> InputProfile::unbind(InputContext context, Control control)
{
    if (!known(context)) {
        return invalid("input.binding.invalid", "Unknown context.");
    }
    const auto removed = std::erase_if(contexts_[static_cast<std::size_t>(context)],
        [&](const Binding& binding) { return binding.control == control; });
    if (removed == 0) {
        return core::Result<void>::failure(
            {core::ErrorCategory::not_found, "input.binding.not_found", "Control is not bound."});
    }
    return core::Result<void>::success();
}

InputSystem::InputSystem()
{
    devices_.emplace(keyboard_device, std::nullopt);
}

InputPlayerId InputSystem::add_player(InputProfile profile)
{
    const auto id = next_player_++;
    Player player{std::move(profile), InputContext::gameplay, {}, false};
    player.state.set_bindings(player.profile.bindings(player.context));
    players_.emplace(id, std::move(player));
    return id;
}

core::Result<void> InputSystem::remove_player(InputPlayerId player)
{
    if (players_.erase(player) == 0) {
        return unknown_player();
    }
    for (auto& [device, assigned] : devices_) {
        if (assigned == player) {
            assigned.reset();
        }
    }
    return core::Result<void>::success();
}

std::optional<InputPlayerId> InputSystem::connect(DeviceId device)
{
    const auto [entry, added] = devices_.try_emplace(device);
    if (added) {
        for (auto& [id, player] : players_) {
            if (player.lost) {
                player.lost = false;
                entry->second = id;
                break;
            }
        }
    }
    return entry->second;
}

std::optional<InputPlayerId> InputSystem::disconnect(DeviceId device)
{
    const auto found = devices_.find(device);
    if (device == keyboard_device || found == devices_.end()) {
        return std::nullopt;
    }
    const auto assigned = found->second;
    if (auto* player = owner(device)) {
        player->state.release_device(device);
        player->lost = true;
    }
    devices_.erase(found);
    return assigned;
}

bool InputSystem::connected(DeviceId device) const noexcept
{
    return devices_.contains(device);
}

bool InputSystem::device_lost(InputPlayerId player) const noexcept
{
    const auto found = players_.find(player);
    return found != players_.end() && found->second.lost;
}

core::Result<void> InputSystem::assign(DeviceId device, InputPlayerId player)
{
    const auto target = players_.find(player);
    if (target == players_.end()) {
        return unknown_player();
    }
    const auto found = devices_.find(device);
    if (found == devices_.end()) {
        return core::Result<void>::failure(
            {core::ErrorCategory::not_found, "input.device.unknown", "Device is not connected."});
    }
    if (found->second != player) {
        if (auto* previous = owner(device)) {
            previous->state.release_device(device);
        }
        found->second = player;
    }
    if (device != keyboard_device) {
        target->second.lost = false;
    }
    return core::Result<void>::success();
}

std::optional<InputPlayerId> InputSystem::player_of(DeviceId device) const noexcept
{
    const auto found = devices_.find(device);
    return found == devices_.end() ? std::nullopt : found->second;
}

core::Result<void> InputSystem::set_profile(InputPlayerId player, InputProfile profile)
{
    const auto found = players_.find(player);
    if (found == players_.end()) {
        return unknown_player();
    }
    found->second.profile = std::move(profile);
    found->second.state.set_bindings(found->second.profile.bindings(found->second.context));
    return core::Result<void>::success();
}

core::Result<void> InputSystem::set_context(InputPlayerId player, InputContext context)
{
    const auto found = players_.find(player);
    if (found == players_.end()) {
        return unknown_player();
    }
    if (!known(context)) {
        return invalid("input.context.invalid", "Unknown input context.");
    }
    if (found->second.context != context) {
        found->second.context = context;
        found->second.state.set_bindings(found->second.profile.bindings(context));
    }
    return core::Result<void>::success();
}

InputSystem::Player* InputSystem::owner(DeviceId device) noexcept
{
    const auto assigned = player_of(device);
    if (!assigned) {
        return nullptr;
    }
    const auto found = players_.find(*assigned);
    return found == players_.end() ? nullptr : &found->second;
}

void InputSystem::control_down(DeviceId device, Control control)
{
    if (auto* player = owner(device)) {
        player->state.control_down(device, control);
    }
}

void InputSystem::control_up(DeviceId device, Control control) noexcept
{
    if (auto* player = owner(device)) {
        player->state.control_up(device, control);
    }
}

void InputSystem::axis_moved(DeviceId device, GamepadAxis axis, float value)
{
    if (auto* player = owner(device)) {
        player->state.axis_moved(device, axis, value);
    }
}

void InputSystem::release_all() noexcept
{
    for (auto& [id, player] : players_) {
        player.state.release_all();
    }
}

void InputSystem::end_step() noexcept
{
    for (auto& [id, player] : players_) {
        player.state.end_step();
    }
}

const InputState* InputSystem::actions(InputPlayerId player) const noexcept
{
    const auto found = players_.find(player);
    return found == players_.end() ? nullptr : &found->second.state;
}

} // namespace retroforge::engine
