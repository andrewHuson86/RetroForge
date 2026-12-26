#include <retroforge/core/currency_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_currency", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool read_data(const Json& currency, CurrencyData& data) {
    const auto most = currency.find("max_balance");
    const auto list = currency.find("denominations");
    // Non-negative integers parse as unsigned.
    if (most == currency.end() || !most->is_number_unsigned() || list == currency.end() ||
        !list->is_array()) {
        return false;
    }
    data.max_balance = most->get<std::uint64_t>();
    for (const auto& entry : *list) {
        if (!entry.is_object() || !entry.contains("id") || !entry["id"].is_string() ||
            !entry.contains("value") || !entry["value"].is_number_unsigned()) {
            return false;
        }
        data.denominations.push_back(
            {entry["id"].get<std::string>(), entry["value"].get<std::uint64_t>()});
    }
    return true;
}

} // namespace

const CurrencyDenomination* CurrencyDefinition::denomination(std::string_view id) const noexcept {
    const auto found = std::find_if(data_.denominations.begin(), data_.denominations.end(),
                                    [id](const auto& entry) { return entry.id == id; });
    return found == data_.denominations.end() ? nullptr : &*found;
}

std::optional<AssetId> CurrencyDefinition::item_id(std::string_view denomination_id) const {
    const std::string role =
        std::string(currency_item_role_prefix) + std::string(denomination_id);
    for (const auto& entry : metadata().dependencies) {
        if (entry.role == role) return entry.asset_id;
    }
    return std::nullopt;
}

Result<void> CurrencyDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::currency_definition) {
        return reject("invalid_asset_kind",
                      "A currency definition must have the currency_definition kind.");
    }
    std::set<std::string> ids;
    std::set<std::uint64_t> values;
    for (const auto& entry : data_.denominations) {
        if (entry.id.find_first_not_of(" \t\r\n") == std::string::npos ||
            !ids.insert(entry.id).second || entry.value == 0 ||
            !values.insert(entry.value).second) {
            return reject("invalid_currency_denomination",
                          "Denominations need unique names and unique positive values.");
        }
    }
    if (!values.contains(1)) {
        return reject("invalid_currency_base", "One denomination must have the value 1.");
    }
    std::set<std::string> roles;
    for (const auto& entry : metadata().dependencies) {
        const std::string_view role = entry.role;
        if (!role.starts_with(currency_item_role_prefix)) continue;
        if (!roles.insert(entry.role).second ||
            !ids.contains(std::string(role.substr(currency_item_role_prefix.size())))) {
            return reject("invalid_currency_item",
                          "An item dependency must name one existing denomination.");
        }
    }
    return Result<void>::success();
}

Result<std::shared_ptr<const CurrencyDefinition>> find_currency_definition(
    const AssetRegistry& registry, const AssetId& id) {
    using Found = Result<std::shared_ptr<const CurrencyDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto currency = std::dynamic_pointer_cast<const CurrencyDefinition>(asset.value());
    if (!currency) {
        return Found::failure({ErrorCategory::invalid_argument, "not_a_currency",
                               "The asset is not a currency definition."});
    }
    return Found::success(std::move(currency));
}

ValidationResult CurrencyDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* currency = dynamic_cast<const CurrencyDefinition*>(&asset);
    if (currency == nullptr || !currency->metadata().validate()) return result;
    if (const auto valid = currency->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.currency." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = currency->id();
        message.object_type = "CurrencyDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult CurrencyReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        if (asset->kind() != AssetKind::currency_definition) continue;
        for (const auto& entry : asset->metadata().dependencies) {
            if (!std::string_view(entry.role).starts_with(currency_item_role_prefix)) continue;
            const auto target = registry.find(entry.asset_id);
            if (!target || target.value()->kind() == AssetKind::item_definition) continue;
            ValidationMessage message;
            message.code = "project.currency.not_an_item";
            message.message = "Currency " + entry.role + " asset " + entry.asset_id.to_string() +
                              " is not an item definition.";
            message.asset_id = asset->id();
            message.object_type = "AssetDependency";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonCurrencyDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::currency_definition;
}

Result<std::string> JsonCurrencyDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* currency = dynamic_cast<const CurrencyDefinition*>(&definition);
    if (currency == nullptr) {
        return Result<std::string>::failure(
            unreadable("The asset is not a currency definition."));
    }
    if (const auto valid = currency->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::currency_definition}.serialize(definition);
    if (!envelope) return envelope;

    Json denominations = Json::array();
    for (const auto& entry : currency->data().denominations) {
        denominations.push_back({{"id", entry.id}, {"value", entry.value}});
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["currency"] = {{"max_balance", currency->data().max_balance},
                                     {"denominations", std::move(denominations)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Currency text is not valid UTF-8."));
    }
}

Result<Definition> JsonCurrencyDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::currency_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("currency");
    CurrencyData data;
    if (object == asset.end() || !object->is_object() || !read_data(*object, data)) {
        return Result<Definition>::failure(unreadable("A currency field is missing or invalid."));
    }
    auto currency =
        std::make_shared<CurrencyDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = currency->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(currency));
}

} // namespace retroforge::core
