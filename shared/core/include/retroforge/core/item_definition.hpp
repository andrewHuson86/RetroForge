#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

// The dependency roles naming the sprites of an item.
inline constexpr std::string_view item_icon_role = "icon";     // Shown in menus.
inline constexpr std::string_view item_sprite_role = "sprite"; // Shown in the world.

using ItemProperty = std::variant<bool, std::int64_t, double, std::string>;

struct ItemData {
    std::string category{"general"};
    std::uint32_t value{};
    std::uint32_t weight{};
    std::uint32_t stack_limit{1};
    std::uint32_t max_quantity{};   // Most one owner may hold; 0 is unlimited.
    std::uint32_t max_durability{}; // 0 means the item has no durability.
    bool usable{false};
    bool consumable{false};
    std::string equipment; // Equipment classification; empty is not equippable.
    bool quest_item{false};
    std::map<std::string, ItemProperty> properties;

    friend bool operator==(const ItemData&, const ItemData&) = default;
};

// Describes an item; its item ID is the asset ID. It has at most one dependency
// with each of item_icon_role and item_sprite_role.
class ItemDefinition final : public AssetDefinition {
public:
    ItemDefinition(AssetMetadata metadata, ItemData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const ItemData& data() const noexcept { return data_; }
    [[nodiscard]] std::optional<AssetId> icon_id() const;
    [[nodiscard]] std::optional<AssetId> sprite_id() const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    ItemData data_;
};

// Fails if the asset is missing or is not an item definition.
[[nodiscard]] Result<std::shared_ptr<const ItemDefinition>> find_item_definition(
    const AssetRegistry& registry, const AssetId& id);

// Reports ItemDefinition::validate() through the validation framework.
class ItemDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports icon and sprite dependencies that name an asset of another kind.
// Assets that do not exist are left to AssetDependencyGraphValidator.
class ItemReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "item" object.
class JsonItemDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
