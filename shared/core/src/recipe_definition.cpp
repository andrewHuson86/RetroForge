#include <retroforge/core/recipe_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/reputation_definition.hpp>
#include <retroforge/core/skill_definition.hpp>

#include "requirement_json.hpp"

#include <array>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;
using Done = Result<void>;

constexpr std::array<const char*, 3> modes{"retained", "consumed", "damaged"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_recipe_data", std::move(message)};
}

Done reject(const char* message) {
    return Done::failure({ErrorCategory::invalid_argument, "invalid_recipe", message});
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

template <typename Number>
bool read_number(const Json& value, Number& output) {
    if (!value.is_number_unsigned() ||
        value.get<std::uint64_t>() > std::numeric_limits<Number>::max()) {
        return false;
    }
    output = value.get<Number>();
    return true;
}

// An absent list is empty. A repeated ID is rejected.
template <typename Number>
bool read_amounts(const Json& object, const char* key, const char* id_key, const char* amount_key,
                  std::map<AssetId, Number>& output) {
    if (!object.contains(key)) return true;
    if (!object[key].is_array()) return false;
    for (const auto& entry : object[key]) {
        AssetId id;
        Number amount{};
        if (!entry.is_object() || !entry.contains(id_key) || !read_id(entry[id_key], id) ||
            !entry.contains(amount_key) || !read_number(entry[amount_key], amount) ||
            !output.emplace(id, amount).second) {
            return false;
        }
    }
    return true;
}

template <typename Number>
Json write_amounts(const std::map<AssetId, Number>& amounts, const char* id_key,
                   const char* amount_key) {
    Json array = Json::array();
    for (const auto& [id, amount] : amounts) {
        array.push_back({{id_key, id.to_string()}, {amount_key, amount}});
    }
    return array;
}

bool read_recipe(const Json& object, RecipeData& data) {
    if (!object.is_object() ||
        !read_amounts(object, "inputs", "item_id", "quantity", data.inputs) ||
        !read_amounts(object, "outputs", "item_id", "quantity", data.outputs) ||
        !read_amounts(object, "item_costs", "item_id", "quantity", data.item_costs) ||
        !read_amounts(object, "currency_costs", "currency_id", "amount", data.currency_costs)) {
        return false;
    }
    if (object.contains("description")) {
        if (!object["description"].is_string()) return false;
        data.description = object["description"].get<std::string>();
    }
    for (const char* key : {"tools", "ability_ids", "requirements", "conditions"}) {
        if (object.contains(key) && !object[key].is_array()) return false;
    }
    for (const auto& entry : object.value("tools", Json::array())) {
        RecipeTool tool;
        if (!entry.is_object() || !entry.contains("item_id") ||
            !read_id(entry["item_id"], tool.item) || !entry.contains("mode") ||
            !entry["mode"].is_string() ||
            (entry.contains("durability_loss") &&
             !read_number(entry["durability_loss"], tool.durability_loss))) {
            return false;
        }
        const auto mode = entry["mode"].get<std::string>();
        std::size_t index = 0;
        while (index < modes.size() && mode != modes[index]) ++index;
        if (index == modes.size()) return false;
        tool.mode = static_cast<ToolMode>(index);
        data.tools.push_back(tool);
    }
    for (const auto& entry : object.value("ability_ids", Json::array())) {
        AssetId ability;
        if (!read_id(entry, ability)) return false;
        data.abilities.push_back(ability);
    }
    for (const auto& entry : object.value("requirements", Json::array())) {
        QuestRequirement need;
        if (!detail::read_requirement(entry, need)) return false;
        data.requirements.push_back(std::move(need));
    }
    for (const auto& entry : object.value("conditions", Json::array())) {
        if (!entry.is_string()) return false;
        data.conditions.push_back(entry.get<std::string>());
    }
    return true;
}

ValidationMessage message_for(const RecipeDefinition& recipe, const Error& error) {
    ValidationMessage message;
    message.code = "asset.recipe." + error.code;
    message.message = error.message;
    message.asset_id = recipe.id();
    message.object_type = "RecipeDefinition";
    return message;
}

} // namespace

Result<void> RecipeDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::recipe_definition) {
        return Done::failure({ErrorCategory::invalid_argument, "invalid_asset_kind",
                              "A recipe must have the recipe_definition kind."});
    }
    std::uint64_t units = 0;
    std::set<AssetId> used;
    const auto quantities = [&](const std::map<AssetId, std::uint32_t>& items) {
        for (const auto& [item, quantity] : items) {
            if (item.is_null() || quantity == 0 || quantity > max_recipe_quantity) return false;
        }
        return true;
    };
    if (!quantities(data_.inputs) || !quantities(data_.outputs) || !quantities(data_.item_costs)) {
        return reject("An item or quantity is invalid.");
    }
    for (const auto& [item, quantity] : data_.inputs) {
        units += quantity;
        used.insert(item);
    }
    if (units < 2) return reject("A recipe needs at least two input units.");
    if (data_.outputs.empty()) return reject("A recipe needs an output.");
    for (const auto& [item, quantity] : data_.item_costs) {
        if (!used.insert(item).second) return reject("An item is both an input and a cost.");
    }
    for (const auto& tool : data_.tools) {
        if (tool.item.is_null() || static_cast<std::size_t>(tool.mode) >= modes.size() ||
            (tool.mode == ToolMode::damaged) != (tool.durability_loss != 0) ||
            !used.insert(tool.item).second) {
            return reject("A tool is invalid or also used another way.");
        }
    }
    for (const auto& [currency, amount] : data_.currency_costs) {
        if (currency.is_null() || amount == 0) return reject("A currency cost is invalid.");
    }
    std::set<AssetId> abilities;
    for (const auto& ability : data_.abilities) {
        if (ability.is_null() || !abilities.insert(ability).second) {
            return reject("An ability is null or repeated.");
        }
    }
    for (const auto& need : data_.requirements) {
        if (!detail::valid_requirement(need)) return reject("A requirement is invalid.");
    }
    std::set<std::string> conditions;
    for (const auto& condition : data_.conditions) {
        if (blank(condition) || !conditions.insert(condition).second) {
            return reject("A condition is blank or repeated.");
        }
    }
    return Done::success();
}

Result<std::shared_ptr<const RecipeDefinition>> find_recipe_definition(
    const AssetRegistry& registry, const AssetId& id) {
    using Found = Result<std::shared_ptr<const RecipeDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto typed = std::dynamic_pointer_cast<const RecipeDefinition>(asset.value());
    if (!typed) {
        return Found::failure({ErrorCategory::invalid_argument, "not_a_recipe",
                               "The asset is not a recipe definition."});
    }
    return Found::success(std::move(typed));
}

Result<void> check_recipe_references(const RecipeData& data, const AssetRegistry& registry) {
    for (const auto* items : {&data.inputs, &data.outputs, &data.item_costs}) {
        for (const auto& [item, quantity] : *items) {
            const auto found = find_item_definition(registry, item);
            if (!found) return Done::failure(found.error());
        }
    }
    for (const auto& tool : data.tools) {
        const auto found = find_item_definition(registry, tool.item);
        if (!found) return Done::failure(found.error());
        if (tool.mode == ToolMode::damaged && found.value()->data().max_durability == 0) {
            return reject("A damaged tool needs durability.");
        }
    }
    for (const auto& [currency, amount] : data.currency_costs) {
        const auto found = find_currency_definition(registry, currency);
        if (!found) return Done::failure(found.error());
    }
    for (const auto& ability : data.abilities) {
        const auto found = find_ability_definition(registry, ability);
        if (!found) return Done::failure(found.error());
    }
    for (const auto& need : data.requirements) {
        if ((need.type == QuestRequirementType::quest_status &&
             !find_quest_definition(registry, need.target)) ||
            (need.type == QuestRequirementType::item &&
             !find_item_definition(registry, need.target)) ||
            (need.type == QuestRequirementType::reputation &&
             !find_reputation_definition(registry, need.target))) {
            return reject("A requirement target is missing.");
        }
    }
    return Done::success();
}

ValidationResult RecipeDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* recipe = dynamic_cast<const RecipeDefinition*>(&asset);
    if (!recipe || !asset.metadata().validate()) return result; // Reported elsewhere.
    if (const auto valid = recipe->validate(); !valid) {
        result.add(message_for(*recipe, valid.error()));
    }
    return result;
}

ValidationResult RecipeReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        const auto* recipe = dynamic_cast<const RecipeDefinition*>(asset.get());
        if (!recipe || !recipe->validate()) continue;
        if (const auto found = check_recipe_references(recipe->data(), registry); !found) {
            result.add(message_for(*recipe, found.error()));
        }
    }
    return result;
}

AssetKind JsonRecipeDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::recipe_definition;
}

Result<std::string> JsonRecipeDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* recipe = dynamic_cast<const RecipeDefinition*>(&definition);
    if (!recipe || !recipe->validate()) {
        return Result<std::string>::failure(unreadable("The asset is not a valid recipe."));
    }
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.serialize(definition);
    if (!envelope) return envelope;
    const auto& data = recipe->data();
    Json tools = Json::array();
    for (const auto& tool : data.tools) {
        tools.push_back({{"item_id", tool.item.to_string()},
                         {"mode", modes[static_cast<std::size_t>(tool.mode)]},
                         {"durability_loss", tool.durability_loss}});
    }
    Json abilities = Json::array();
    for (const auto& ability : data.abilities) abilities.push_back(ability.to_string());
    try {
        Json document = Json::parse(envelope.value());
        document["asset"]["recipe"] = {
            {"description", data.description},
            {"inputs", write_amounts(data.inputs, "item_id", "quantity")},
            {"outputs", write_amounts(data.outputs, "item_id", "quantity")},
            {"tools", std::move(tools)},
            {"item_costs", write_amounts(data.item_costs, "item_id", "quantity")},
            {"currency_costs", write_amounts(data.currency_costs, "currency_id", "amount")},
            {"ability_ids", std::move(abilities)},
            {"requirements", detail::write_requirements(data.requirements)},
            {"conditions", data.conditions}};
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Recipe text is not valid UTF-8."));
    }
}

Result<Definition> JsonRecipeDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    RecipeData data;
    if (!asset.contains("recipe") || !read_recipe(asset["recipe"], data)) {
        return Result<Definition>::failure(unreadable("A recipe field is missing or invalid."));
    }
    auto recipe = std::make_shared<RecipeDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = recipe->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(recipe));
}

} // namespace retroforge::core
