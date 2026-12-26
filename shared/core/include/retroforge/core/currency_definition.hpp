#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

// A dependency with this role prefix, followed by a denomination ID, names the
// item definition that represents that denomination.
inline constexpr std::string_view currency_item_role_prefix = "denomination.";

struct CurrencyDenomination {
    std::string id;         // Chosen by the game; unique within the currency.
    std::uint64_t value{1}; // Worth in base units.

    friend bool operator==(const CurrencyDenomination&, const CurrencyDenomination&) = default;
};

struct CurrencyData {
    // One of them must have the value 1: it is the base unit.
    std::vector<CurrencyDenomination> denominations;
    std::uint64_t max_balance{}; // Most base units one owner may hold; 0 is unlimited.

    friend bool operator==(const CurrencyData&, const CurrencyData&) = default;
};

// Describes a currency; its currency ID is the asset ID.
class CurrencyDefinition final : public AssetDefinition {
public:
    CurrencyDefinition(AssetMetadata metadata, CurrencyData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const CurrencyData& data() const noexcept { return data_; }
    // Null if there is no such denomination.
    [[nodiscard]] const CurrencyDenomination* denomination(std::string_view id) const noexcept;
    // The item representing a denomination, if it has one.
    [[nodiscard]] std::optional<AssetId> item_id(std::string_view denomination_id) const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    CurrencyData data_;
};

// Fails if the asset is missing or is not a currency definition.
[[nodiscard]] Result<std::shared_ptr<const CurrencyDefinition>> find_currency_definition(
    const AssetRegistry& registry, const AssetId& id);

// Reports CurrencyDefinition::validate() through the validation framework.
class CurrencyDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports denomination items that are assets of another kind. Assets that do
// not exist are left to AssetDependencyGraphValidator.
class CurrencyReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "currency" object.
class JsonCurrencyDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
