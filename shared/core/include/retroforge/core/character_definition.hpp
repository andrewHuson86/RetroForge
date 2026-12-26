#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/core/movement_capability.hpp>

namespace retroforge::core {

// The dependency roles of a character definition.
inline constexpr std::string_view character_layout_role = "layout"; // Required, one.
inline constexpr std::string_view character_sprite_role = "sprite"; // Optional, one.
// A role prefix followed by a game-chosen name, such as "animation.walk".
inline constexpr std::string_view character_animation_prefix = "animation.";

struct CharacterData {
    EquipmentStats statistics; // Base values by attribute name.
    std::uint32_t max_health{1};
    std::uint32_t movement_capabilities{movement_capability::walk};
    std::vector<std::string> interactions; // Names chosen by the game.
    std::string behavior;                  // AI behaviour name; may be empty.
    std::uint32_t max_stacks{};            // Inventory limit; 0 is unlimited.
    std::uint64_t max_weight{};            // Inventory limit; 0 is unlimited.

    friend bool operator==(const CharacterData&, const CharacterData&) = default;
};

// Describes a kind of character. Runtime state belongs to engine::Character.
class CharacterDefinition final : public AssetDefinition {
public:
    CharacterDefinition(AssetMetadata metadata, CharacterData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const CharacterData& data() const noexcept { return data_; }
    [[nodiscard]] std::optional<AssetId> layout_id() const;
    [[nodiscard]] std::optional<AssetId> sprite_id() const;
    // The animation with the role "animation.<name>".
    [[nodiscard]] std::optional<AssetId> animation_id(std::string_view name) const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    CharacterData data_;
};

// Reports CharacterDefinition::validate() through the validation framework.
class CharacterDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports layout, sprite and animation dependencies of another kind. Assets that
// do not exist are left to AssetDependencyGraphValidator.
class CharacterReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "character" object.
class JsonCharacterDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
