#include <retroforge/core/spell_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/skill_definition.hpp>
#include <retroforge/core/effect_definition.hpp>

#include <array>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;
using Done = Result<void>;

constexpr std::array<const char*, 3> targets{"self", "character", "object"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_spell_data", std::move(message)};
}

Done reject(const char* message) {
    return Done::failure({ErrorCategory::invalid_argument, "invalid_spell", message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool read_id(const Json& value, AssetId& output) {
    if (!value.is_string()) return false;
    const auto id = AssetId::parse(value.get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

// An absent field keeps its default.
bool read_number(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

bool read_spell(const Json& object, SpellData& data) {
    if (!object.is_object() || !object.contains("ability_id") ||
        !read_id(object["ability_id"], data.ability) || !object.contains("target") ||
        !object["target"].is_string() || !read_number(object, "range", data.range) ||
        !read_number(object, "cooldown_ms", data.cooldown_ms) ||
        !read_number(object, "health_cost", data.health_cost)) {
        return false;
    }
    const auto target = object["target"].get<std::string>();
    std::size_t index = 0;
    while (index < targets.size() && target != targets[index]) ++index;
    if (index == targets.size()) return false;
    data.target = static_cast<SpellTarget>(index);
    if (object.contains("item_costs")) {
        if (!object["item_costs"].is_array()) return false;
        for (const auto& entry : object["item_costs"]) {
            AssetId item;
            std::uint32_t quantity = 0;
            if (!entry.is_object() || !entry.contains("item_id") ||
                !read_id(entry["item_id"], item) || !read_number(entry, "quantity", quantity) ||
                !data.item_costs.emplace(item, quantity).second) {
                return false;
            }
        }
    }
    if (object.contains("currency_costs")) {
        if (!object["currency_costs"].is_array()) return false;
        for (const auto& entry : object["currency_costs"]) {
            AssetId currency;
            if (!entry.is_object() || !entry.contains("currency_id") ||
                !read_id(entry["currency_id"], currency) || !entry.contains("amount") ||
                !entry["amount"].is_number_unsigned() ||
                !data.currency_costs.emplace(currency, entry["amount"].get<std::uint64_t>())
                     .second) {
                return false;
            }
        }
    }
    if (object.contains("conditions")) {
        if (!object["conditions"].is_array()) return false;
        for (const auto& entry : object["conditions"]) {
            if (!entry.is_string()) return false;
            data.conditions.push_back(entry.get<std::string>());
        }
    }
    if (object.contains("effect_ids")) {
        if (!object["effect_ids"].is_array()) return false;
        for (const auto& entry : object["effect_ids"]) {
            AssetId effect;
            if (!read_id(entry, effect)) return false;
            data.effects.push_back(effect);
        }
    }
    if (object.contains("interaction")) {
        if (!object["interaction"].is_string()) return false;
        data.interaction = object["interaction"].get<std::string>();
    }
    return true;
}

ValidationMessage message_for(const SpellDefinition& spell, const Error& error) {
    ValidationMessage message;
    message.code = "asset.spell." + error.code;
    message.message = error.message;
    message.asset_id = spell.id();
    message.object_type = "SpellDefinition";
    return message;
}

} // namespace

Result<void> SpellDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::spell_definition) {
        return Done::failure({ErrorCategory::invalid_argument, "invalid_asset_kind",
                              "A spell must have the spell_definition kind."});
    }
    if (static_cast<std::size_t>(data_.target) >= targets.size()) {
        return reject("The target is unknown.");
    }
    if (data_.ability.is_null()) return reject("A spell needs an ability.");
    if (data_.health_cost > max_spell_cost) return reject("The health cost is too large.");
    for (const auto& [item, quantity] : data_.item_costs) {
        if (item.is_null() || quantity == 0 || quantity > max_spell_cost) {
            return reject("An item cost is invalid.");
        }
    }
    for (const auto& [currency, amount] : data_.currency_costs) {
        if (currency.is_null() || amount == 0) return reject("A currency cost is invalid.");
    }
    std::set<std::string> conditions;
    for (const auto& condition : data_.conditions) {
        if (blank(condition) || !conditions.insert(condition).second) {
            return reject("A condition is blank or repeated.");
        }
    }
    std::set<AssetId> effects;
    for (const auto& effect : data_.effects) {
        if (effect.is_null() || !effects.insert(effect).second) {
            return reject("An effect is null or repeated.");
        }
    }
    if (data_.target == SpellTarget::object) {
        if (blank(data_.interaction) || !data_.effects.empty()) {
            return reject("An object spell has an interaction and no effects.");
        }
    } else if (data_.effects.empty() || !data_.interaction.empty()) {
        return reject("A character spell has effects and no interaction.");
    }
    if (data_.target == SpellTarget::self && data_.range != 0) {
        return reject("A self spell has no range.");
    }
    return Done::success();
}

Result<std::shared_ptr<const SpellDefinition>> find_spell_definition(const AssetRegistry& registry,
                                                                     const AssetId& id) {
    using Found = Result<std::shared_ptr<const SpellDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto typed = std::dynamic_pointer_cast<const SpellDefinition>(asset.value());
    if (!typed) {
        return Found::failure({ErrorCategory::invalid_argument, "not_a_spell",
                               "The asset is not a spell definition."});
    }
    return Found::success(std::move(typed));
}

Result<void> check_spell_references(const SpellData& data, const AssetRegistry& registry) {
    const auto ability = find_ability_definition(registry, data.ability);
    if (!ability) return Done::failure(ability.error());
    if (ability.value()->data().activation != AbilityActivation::activated) {
        return reject("A spell's ability must be activated.");
    }
    for (const auto& effect : data.effects) {
        const auto found = find_effect_definition(registry, effect);
        if (!found) return Done::failure(found.error());
    }
    for (const auto& [item, quantity] : data.item_costs) {
        const auto found = find_item_definition(registry, item);
        if (!found) return Done::failure(found.error());
    }
    for (const auto& [currency, amount] : data.currency_costs) {
        const auto found = find_currency_definition(registry, currency);
        if (!found) return Done::failure(found.error());
    }
    return Done::success();
}

ValidationResult SpellDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* spell = dynamic_cast<const SpellDefinition*>(&asset);
    if (!spell || !asset.metadata().validate()) return result; // Reported elsewhere.
    if (const auto valid = spell->validate(); !valid) {
        result.add(message_for(*spell, valid.error()));
    }
    return result;
}

ValidationResult SpellReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        const auto* spell = dynamic_cast<const SpellDefinition*>(asset.get());
        if (!spell || !spell->validate()) continue;
        if (const auto found = check_spell_references(spell->data(), registry); !found) {
            result.add(message_for(*spell, found.error()));
        }
    }
    return result;
}

AssetKind JsonSpellDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::spell_definition;
}

Result<std::string> JsonSpellDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* spell = dynamic_cast<const SpellDefinition*>(&definition);
    if (!spell || !spell->validate()) {
        return Result<std::string>::failure(unreadable("The asset is not a valid spell."));
    }
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.serialize(definition);
    if (!envelope) return envelope;
    const auto& data = spell->data();
    Json costs = Json::array();
    for (const auto& [item, quantity] : data.item_costs) {
        costs.push_back({{"item_id", item.to_string()}, {"quantity", quantity}});
    }
    Json money = Json::array();
    for (const auto& [currency, amount] : data.currency_costs) {
        money.push_back({{"currency_id", currency.to_string()}, {"amount", amount}});
    }
    Json effects = Json::array();
    for (const auto& effect : data.effects) effects.push_back(effect.to_string());
    Json document = Json::parse(envelope.value());
    document["asset"]["spell"] = {
        {"ability_id", data.ability.to_string()},
        {"target", targets[static_cast<std::size_t>(data.target)]},
        {"range", data.range},
        {"cooldown_ms", data.cooldown_ms},
        {"health_cost", data.health_cost},
        {"item_costs", std::move(costs)},
        {"currency_costs", std::move(money)},
        {"conditions", data.conditions},
        {"effect_ids", std::move(effects)},
        {"interaction", data.interaction}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Spell text is not valid UTF-8."));
    }
}

Result<Definition> JsonSpellDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    SpellData data;
    if (!asset.contains("spell") || !read_spell(asset["spell"], data)) {
        return Result<Definition>::failure(unreadable("A spell field is missing or invalid."));
    }
    auto spell = std::make_shared<SpellDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = spell->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(spell));
}

} // namespace retroforge::core
