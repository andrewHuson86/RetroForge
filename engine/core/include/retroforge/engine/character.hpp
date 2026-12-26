#pragma once

#include <retroforge/core/character_definition.hpp>
#include <retroforge/engine/components.hpp>
#include <retroforge/engine/equipment.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace retroforge::engine {

// Who gives this character its commands. This is not a player assignment.
enum class CharacterControl : std::uint8_t { inactive, human, ai, scripted };

// What the AI is doing. The behaviour name is for the game to interpret.
enum class CharacterAiMode : std::uint8_t { idle, follow, stay };

struct CharacterAiState {
    CharacterAiMode mode{CharacterAiMode::idle};
    std::string behavior;
    core::AssetId follow_target{}; // A character instance ID; only when following.

    friend bool operator==(const CharacterAiState&, const CharacterAiState&) = default;
};

// One character in a playthrough. Its instance ID stays the same across saves
// and map sections; an entity refers to it with a CharacterReferenceComponent.
// The registry must outlive the character. Not thread safe.
class Character {
public:
    // A new character with the definition's starting values and a new identity.
    [[nodiscard]] static core::Result<std::unique_ptr<Character>> create(
        const core::AssetRegistry& registry, const core::AssetId& definition_id);
    // A saved character. Listeners are not saved.
    [[nodiscard]] static core::Result<std::unique_ptr<Character>> restore(
        const core::AssetRegistry& registry, std::string_view serialized);
    // The whole runtime state as JSON.
    [[nodiscard]] core::Result<std::string> serialize() const;

    Character(const Character&) = delete; // A copy would duplicate items.
    Character& operator=(const Character&) = delete;

    [[nodiscard]] const core::AssetId& instance_id() const noexcept { return instance_id_; }
    [[nodiscard]] const core::CharacterDefinition& definition() const noexcept {
        return *definition_;
    }

    [[nodiscard]] Inventory& inventory() noexcept { return inventory_; }
    [[nodiscard]] const Inventory& inventory() const noexcept { return inventory_; }
    [[nodiscard]] Equipment& equipment() noexcept { return equipment_; }
    [[nodiscard]] const Equipment& equipment() const noexcept { return equipment_; }

    // Equipment operations on this inventory, with the base statistics as
    // attributes.
    [[nodiscard]] core::Result<void> equip(const core::AssetId& item_instance,
                                           const std::string& slot) {
        return equipment_.equip(inventory_, item_instance, slot, statistics_);
    }
    [[nodiscard]] core::Result<void> swap(const core::AssetId& item_instance,
                                          const std::string& slot) {
        return equipment_.swap(inventory_, item_instance, slot, statistics_);
    }
    [[nodiscard]] core::Result<void> unequip(const std::string& slot) {
        return equipment_.unequip(slot, inventory_);
    }

    // The character's own values, without equipment.
    [[nodiscard]] const core::EquipmentStats& base_statistics() const noexcept {
        return statistics_;
    }
    [[nodiscard]] core::Result<void> set_statistic(const std::string& name, std::int64_t value);
    // Base values plus equipment modifiers, stopping at the integer limits.
    [[nodiscard]] core::Result<core::EquipmentStats> statistics() const;

    [[nodiscard]] std::uint32_t health() const noexcept { return health_; }
    [[nodiscard]] std::uint32_t max_health() const noexcept {
        return definition_->data().max_health;
    }
    [[nodiscard]] core::Result<void> set_health(std::uint32_t health);

    [[nodiscard]] std::uint32_t movement_capabilities() const noexcept { return capabilities_; }
    [[nodiscard]] core::Result<void> set_movement_capabilities(std::uint32_t capabilities);

    [[nodiscard]] bool can_interact(std::string_view interaction) const noexcept;

    [[nodiscard]] bool available() const noexcept { return available_; }
    void set_available(bool available) noexcept { available_ = available; }

    [[nodiscard]] CharacterControl control() const noexcept { return control_; }
    void set_control(CharacterControl control) noexcept { control_ = control; }

    [[nodiscard]] const CharacterAiState& ai_state() const noexcept { return ai_; }
    // A follow target is required when following and forbidden otherwise.
    [[nodiscard]] core::Result<void> set_ai_state(CharacterAiState state);

private:
    Character(const core::AssetRegistry& registry,
              std::shared_ptr<const core::CharacterDefinition> definition,
              const core::AssetId& instance_id);

    std::shared_ptr<const core::CharacterDefinition> definition_;
    core::AssetId instance_id_;
    Inventory inventory_;
    Equipment equipment_;
    core::EquipmentStats statistics_;
    std::uint32_t health_;
    std::uint32_t capabilities_;
    bool available_{true};
    CharacterControl control_{CharacterControl::inactive};
    CharacterAiState ai_;
};

// The interface for human and AI control. A game implements one per source of
// commands.
class CharacterController {
public:
    virtual ~CharacterController() = default;
    // The control state this controller serves.
    [[nodiscard]] virtual CharacterControl source() const noexcept = 0;
    [[nodiscard]] virtual MovementCommand command(const Character& character) = 0;
};

// Asks the controller for a command. Fails if the character is unavailable,
// inactive or controlled by another source.
[[nodiscard]] core::Result<MovementCommand> control_character(const Character& character,
                                                             CharacterController& controller);

} // namespace retroforge::engine
