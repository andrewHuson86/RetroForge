#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/item_definition.hpp>

namespace retroforge::core {

// The dependency roles of an equipment definition. Each occurs at most once.
inline constexpr std::string_view equipment_item_role = "item";     // Required.
inline constexpr std::string_view equipment_layout_role = "layout"; // Required.
// Optional sprite or animation shown on the wearer. Icons stay on the item.
inline constexpr std::string_view equipment_appearance_role = "appearance";

// The slots and categories a game allows. Both are names chosen by the game.
struct EquipmentLayoutData {
    std::vector<std::string> slots;
    std::vector<std::string> categories;

    friend bool operator==(const EquipmentLayoutData&, const EquipmentLayoutData&) = default;
};

class EquipmentLayout final : public AssetDefinition {
public:
    EquipmentLayout(AssetMetadata metadata, EquipmentLayoutData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const EquipmentLayoutData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    EquipmentLayoutData data_;
};

enum class EquipmentTrigger : std::uint8_t { equip, unequip, equipped };

// A named effect for the game to interpret; nothing runs it yet.
struct EquipmentEffect {
    EquipmentTrigger trigger{EquipmentTrigger::equipped};
    std::string effect;
    std::map<std::string, ItemProperty> parameters;

    friend bool operator==(const EquipmentEffect&, const EquipmentEffect&) = default;
};

using EquipmentStats = std::map<std::string, std::int64_t>;

// Category, weight and maximum durability are not here: they are the item's
// ItemData::equipment, weight and max_durability.
struct EquipmentData {
    std::vector<std::string> slots; // Any one of these can hold the equipment.
    EquipmentStats requirements;    // Attribute name to minimum value.
    EquipmentStats modifiers;       // Attribute name to change.
    EquipmentStats attack;          // Attack type to value.
    EquipmentStats protection;      // Damage type to value.
    std::vector<EquipmentEffect> effects;

    friend bool operator==(const EquipmentData&, const EquipmentData&) = default;
};

// Makes one item definition equippable.
class EquipmentDefinition final : public AssetDefinition {
public:
    EquipmentDefinition(AssetMetadata metadata, EquipmentData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const EquipmentData& data() const noexcept { return data_; }
    [[nodiscard]] std::optional<AssetId> item_id() const;
    [[nodiscard]] std::optional<AssetId> layout_id() const;
    [[nodiscard]] std::optional<AssetId> appearance_id() const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    EquipmentData data_;
};

// Reports validate() of equipment definitions and layouts.
class EquipmentValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports wrong-kind references, unclassified items, unknown slots and
// categories, and items with two equipment definitions. Warns about classified
// items with none. Missing assets are left to AssetDependencyGraphValidator.
class EquipmentReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "equipment" object.
class JsonEquipmentDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

// The common asset document with an added "equipment_layout" object.
class JsonEquipmentLayoutCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
