#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/engine/inventory.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace retroforge::engine {

// The worth in base units of a number of one denomination.
[[nodiscard]] core::Result<std::uint64_t> currency_amount(
    const core::CurrencyDefinition& currency, std::string_view denomination_id,
    std::uint64_t count);

struct CurrencyConversion {
    std::uint64_t count{};     // Whole units of the target denomination.
    std::uint64_t remainder{}; // Base units left over.
};

[[nodiscard]] core::Result<CurrencyConversion> convert_currency(
    const core::CurrencyDefinition& currency, std::string_view from_id, std::uint64_t count,
    std::string_view to_id);

// Splits base units into denominations, largest first. Zero counts are omitted.
[[nodiscard]] core::Result<std::map<std::string, std::uint64_t>> break_down_currency(
    const core::CurrencyDefinition& currency, std::uint64_t amount);

// The worth of the currency items held in an inventory.
[[nodiscard]] core::Result<std::uint64_t> currency_item_value(
    const core::CurrencyDefinition& currency, const Inventory& inventory);

// Replaces currency items of one denomination with another of equal worth.
// Fails, changing nothing, unless the conversion is exact.
[[nodiscard]] core::Result<void> exchange_currency_items(
    const core::CurrencyDefinition& currency, Inventory& inventory, std::string_view from_id,
    std::uint32_t count, std::string_view to_id);

// Dedicated balances held by one owner, in base units. Every operation either
// succeeds completely or changes nothing. The registry must outlive the wallet.
// Not thread safe.
class Wallet {
public:
    explicit Wallet(const core::AssetRegistry& registry) : registry_(registry) {}
    Wallet(const Wallet&) = delete; // A copy would duplicate money.
    Wallet& operator=(const Wallet&) = delete;

    [[nodiscard]] std::uint64_t balance(const core::AssetId& currency_id) const noexcept;

    [[nodiscard]] core::Result<void> add(const core::AssetId& currency_id, std::uint64_t amount);
    [[nodiscard]] core::Result<void> remove(const core::AssetId& currency_id,
                                            std::uint64_t amount);
    [[nodiscard]] core::Result<void> transfer(Wallet& to, const core::AssetId& currency_id,
                                              std::uint64_t amount);

    // This owner's limit, in addition to the definition's; 0 forbids the
    // currency. Fails if the balance is already higher.
    [[nodiscard]] core::Result<void> set_limit(const core::AssetId& currency_id,
                                               std::uint64_t most);
    void clear_limit(const core::AssetId& currency_id) noexcept { limits_.erase(currency_id); }

    // The limits and balances as JSON.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces the limits and balances with saved ones.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    friend class CraftingService; // Takes several currencies atomically.

    using Amounts = std::map<core::AssetId, std::uint64_t>;

    [[nodiscard]] core::Result<void> check(const core::AssetId& currency_id, std::uint64_t amount,
                                           const Amounts& limits) const;

    const core::AssetRegistry& registry_;
    Amounts balances_; // No zero entries.
    Amounts limits_;
};

} // namespace retroforge::engine
