#include <retroforge/engine/currency.hpp>

#include <algorithm>
#include <limits>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;
using Amount = core::Result<std::uint64_t>;
using Json = nlohmann::ordered_json;

core::Error error(const char* code, const char* message,
                  core::ErrorCategory category = core::ErrorCategory::invalid_argument) {
    return {category, code, message};
}

Done reject(const char* code, const char* message) {
    return Done::failure(error(code, message));
}

core::Error unknown_denomination() {
    return error("currency.denomination", "No such denomination.",
                 core::ErrorCategory::not_found);
}

Done unreadable() {
    return Done::failure(error("currency.invalid_document", "The wallet document is invalid.",
                               core::ErrorCategory::serialization));
}

bool read_amounts(const Json& object, std::map<core::AssetId, std::uint64_t>& output) {
    if (!object.is_object()) return false;
    for (const auto& [name, value] : object.items()) {
        const auto id = core::AssetId::parse(name);
        if (!id || !value.is_number_unsigned() ||
            !output.emplace(id.value(), value.get<std::uint64_t>()).second) {
            return false;
        }
    }
    return true;
}

} // namespace

core::Result<std::uint64_t> currency_amount(const core::CurrencyDefinition& currency,
                                            std::string_view denomination_id,
                                            std::uint64_t count) {
    if (const auto valid = currency.validate(); !valid) return Amount::failure(valid.error());
    const auto* entry = currency.denomination(denomination_id);
    if (!entry) return Amount::failure(unknown_denomination());
    if (count > std::numeric_limits<std::uint64_t>::max() / entry->value) {
        return Amount::failure(error("currency.overflow", "The amount is too large."));
    }
    return Amount::success(count * entry->value);
}

core::Result<CurrencyConversion> convert_currency(const core::CurrencyDefinition& currency,
                                                  std::string_view from_id, std::uint64_t count,
                                                  std::string_view to_id) {
    using Converted = core::Result<CurrencyConversion>;
    const auto amount = currency_amount(currency, from_id, count);
    if (!amount) return Converted::failure(amount.error());
    const auto* to = currency.denomination(to_id);
    if (!to) return Converted::failure(unknown_denomination());
    return Converted::success({amount.value() / to->value, amount.value() % to->value});
}

core::Result<std::map<std::string, std::uint64_t>> break_down_currency(
    const core::CurrencyDefinition& currency, std::uint64_t amount) {
    using Parts = core::Result<std::map<std::string, std::uint64_t>>;
    if (const auto valid = currency.validate(); !valid) return Parts::failure(valid.error());
    auto entries = currency.data().denominations;
    std::sort(entries.begin(), entries.end(),
              [](const auto& lhs, const auto& rhs) { return lhs.value > rhs.value; });
    std::map<std::string, std::uint64_t> parts;
    for (const auto& entry : entries) {
        if (amount >= entry.value) parts.emplace(entry.id, amount / entry.value);
        amount %= entry.value;
    }
    return Parts::success(std::move(parts));
}

core::Result<std::uint64_t> currency_item_value(const core::CurrencyDefinition& currency,
                                                const Inventory& inventory) {
    std::uint64_t total = 0;
    for (const auto& entry : currency.data().denominations) {
        const auto item = currency.item_id(entry.id);
        if (!item) continue;
        const auto worth = currency_amount(currency, entry.id, inventory.count(*item));
        if (!worth) return worth;
        if (worth.value() > std::numeric_limits<std::uint64_t>::max() - total) {
            return Amount::failure(error("currency.overflow", "The amount is too large."));
        }
        total += worth.value();
    }
    return Amount::success(total);
}

core::Result<void> exchange_currency_items(const core::CurrencyDefinition& currency,
                                           Inventory& inventory, std::string_view from_id,
                                           std::uint32_t count, std::string_view to_id) {
    const auto converted = convert_currency(currency, from_id, count, to_id);
    if (!converted) return Done::failure(converted.error());
    const auto from = currency.item_id(from_id);
    const auto to = currency.item_id(to_id);
    if (!from || !to) {
        return reject("currency.no_item", "Both denominations need an item.");
    }
    if (converted.value().remainder != 0 ||
        converted.value().count > std::numeric_limits<std::uint32_t>::max()) {
        return reject("currency.inexact_exchange", "The exchange is not exact or too large.");
    }
    return inventory.exchange(*from, count, *to,
                              static_cast<std::uint32_t>(converted.value().count));
}

std::uint64_t Wallet::balance(const core::AssetId& currency_id) const noexcept {
    const auto found = balances_.find(currency_id);
    return found == balances_.end() ? 0 : found->second;
}

core::Result<void> Wallet::check(const core::AssetId& currency_id, std::uint64_t amount,
                                 const Amounts& limits) const {
    const auto currency = core::find_currency_definition(registry_, currency_id);
    if (!currency) return Done::failure(currency.error());
    if (const auto valid = currency.value()->validate(); !valid) return valid;
    const std::uint64_t most = currency.value()->data().max_balance;
    const auto limit = limits.find(currency_id);
    if ((most != 0 && amount > most) || (limit != limits.end() && amount > limit->second)) {
        return reject("currency.limit", "The balance limit would be exceeded.");
    }
    return Done::success();
}

core::Result<void> Wallet::add(const core::AssetId& currency_id, std::uint64_t amount) {
    if (amount == 0) return reject("currency.amount", "Amount must be positive.");
    const auto held = balance(currency_id);
    if (amount > std::numeric_limits<std::uint64_t>::max() - held) {
        return reject("currency.overflow", "The amount is too large.");
    }
    if (const auto valid = check(currency_id, held + amount, limits_); !valid) return valid;
    balances_[currency_id] = held + amount;
    return Done::success();
}

core::Result<void> Wallet::remove(const core::AssetId& currency_id, std::uint64_t amount) {
    if (amount == 0) return reject("currency.amount", "Amount must be positive.");
    const auto held = balance(currency_id);
    if (amount > held) return reject("currency.insufficient_funds", "Insufficient funds.");
    if (amount == held) {
        balances_.erase(currency_id);
    } else {
        balances_[currency_id] = held - amount;
    }
    return Done::success();
}

core::Result<void> Wallet::transfer(Wallet& to, const core::AssetId& currency_id,
                                    std::uint64_t amount) {
    if (&to == this) return reject("currency.same_wallet", "Source and destination match.");
    if (amount > balance(currency_id)) {
        return reject("currency.insufficient_funds", "Insufficient funds.");
    }
    // Adding first means a refusal changes nothing; the removal cannot then
    // fail, because the amount is positive and held.
    if (const auto added = to.add(currency_id, amount); !added) return added;
    return remove(currency_id, amount);
}

core::Result<void> Wallet::set_limit(const core::AssetId& currency_id, std::uint64_t most) {
    Amounts next = limits_;
    next[currency_id] = most;
    if (const auto valid = check(currency_id, balance(currency_id), next); !valid) return valid;
    limits_.swap(next);
    return Done::success();
}

core::Result<std::string> Wallet::serialize() const {
    const auto write = [](const Amounts& amounts) {
        Json object = Json::object();
        for (const auto& [id, amount] : amounts) object[id.to_string()] = amount;
        return object;
    };
    const Json document = {
        {"format_version", 1},
        {"wallet", {{"limits", write(limits_)}, {"balances", write(balances_)}}}};
    return core::Result<std::string>::success(document.dump(2));
}

core::Result<void> Wallet::load(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("wallet")) {
        return unreadable();
    }
    const Json& wallet = document["wallet"];
    Amounts limits;
    Amounts balances;
    if (!wallet.is_object() || !wallet.contains("limits") || !wallet.contains("balances") ||
        !read_amounts(wallet["limits"], limits) ||
        !read_amounts(wallet["balances"], balances)) {
        return unreadable();
    }
    for (const auto& [id, most] : limits) {
        if (const auto valid = check(id, 0, limits); !valid) return valid;
    }
    for (const auto& [id, amount] : balances) {
        if (amount == 0) return unreadable();
        if (const auto valid = check(id, amount, limits); !valid) return valid;
    }
    balances_.swap(balances);
    limits_.swap(limits);
    return Done::success();
}

} // namespace retroforge::engine
