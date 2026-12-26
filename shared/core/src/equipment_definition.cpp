#include <retroforge/core/equipment_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

#include "property_json.hpp"

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

// In EquipmentTrigger order.
constexpr std::array<std::string_view, 3> trigger_names{"equip", "unequip", "equipped"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_equipment", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

// Not empty, no blank names and no repeats.
bool names(const std::vector<std::string>& list) {
    std::set<std::string> seen;
    return !list.empty() && std::all_of(list.begin(), list.end(), [&](const auto& name) {
        return !blank(name) && seen.insert(name).second;
    });
}

bool contains(const std::vector<std::string>& list, const std::string& name) {
    return std::find(list.begin(), list.end(), name) != list.end();
}

std::optional<AssetId> dependency(const AssetMetadata& metadata, std::string_view role) {
    for (const auto& entry : metadata.dependencies) {
        if (entry.role == role) return entry.asset_id;
    }
    return std::nullopt;
}

bool read_names(const Json& object, const char* key, std::vector<std::string>& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_array()) return false;
    for (const auto& value : *it) {
        if (!value.is_string()) return false;
        output.push_back(value.get<std::string>());
    }
    return true;
}

bool read_stats(const Json& object, const char* key, EquipmentStats& output) {
    std::map<std::string, ItemProperty> values;
    if (!read_properties(object, key, values)) return false;
    for (const auto& [name, value] : values) {
        const auto* number = std::get_if<std::int64_t>(&value);
        if (number == nullptr) return false;
        output[name] = *number;
    }
    return true;
}

bool read_effects(const Json& object, std::vector<EquipmentEffect>& output) {
    const auto list = object.find("effects");
    if (list == object.end() || !list->is_array()) return false;
    for (const auto& entry : *list) {
        if (!entry.is_object() || !entry.contains("trigger") || !entry["trigger"].is_string() ||
            !entry.contains("effect") || !entry["effect"].is_string()) {
            return false;
        }
        const auto trigger = std::find(trigger_names.begin(), trigger_names.end(),
                                       entry["trigger"].get<std::string>());
        EquipmentEffect effect;
        if (trigger == trigger_names.end() ||
            !read_properties(entry, "parameters", effect.parameters)) {
            return false;
        }
        effect.trigger = static_cast<EquipmentTrigger>(trigger - trigger_names.begin());
        effect.effect = entry["effect"].get<std::string>();
        output.push_back(std::move(effect));
    }
    return true;
}

// Adds the payload to the common document.
Result<std::string> write_document(const AssetDefinition& definition, const char* key,
                                   Json payload) {
    const auto envelope = JsonAssetDefinitionCodec{definition.kind()}.serialize(definition);
    if (!envelope) return envelope;
    Json document = Json::parse(envelope.value());
    document["asset"][key] = std::move(payload);
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Equipment text is not valid UTF-8."));
    }
}

template <typename Type, typename Data, typename Read>
Result<Definition> read_document(std::string_view serialized, AssetKind kind, const char* key,
                                 Read read) {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{kind}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find(key);
    Data data;
    if (object == asset.end() || !object->is_object() || !read(*object, data)) {
        return Result<Definition>::failure(
            unreadable("An equipment field is missing or invalid."));
    }
    auto made = std::make_shared<Type>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = made->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(made));
}

ValidationMessage message(const AssetId& asset, std::string code, std::string text,
                          std::string field) {
    ValidationMessage output;
    output.code = std::move(code);
    output.message = std::move(text);
    output.asset_id = asset;
    output.object_type = "EquipmentDefinition";
    output.field_path = std::move(field);
    return output;
}

} // namespace

Result<void> EquipmentLayout::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::equipment_layout) {
        return reject("invalid_asset_kind",
                      "An equipment layout must have the equipment_layout kind.");
    }
    if (!names(data_.slots) || !names(data_.categories)) {
        return reject("invalid_equipment_layout",
                      "A layout needs slots and categories with unique, non-blank names.");
    }
    return Result<void>::success();
}

std::optional<AssetId> EquipmentDefinition::item_id() const {
    return dependency(metadata(), equipment_item_role);
}

std::optional<AssetId> EquipmentDefinition::layout_id() const {
    return dependency(metadata(), equipment_layout_role);
}

std::optional<AssetId> EquipmentDefinition::appearance_id() const {
    return dependency(metadata(), equipment_appearance_role);
}

Result<void> EquipmentDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::equipment_definition) {
        return reject("invalid_asset_kind",
                      "An equipment definition must have the equipment_definition kind.");
    }
    const auto count = [this](std::string_view role) {
        return std::count_if(metadata().dependencies.begin(), metadata().dependencies.end(),
                             [role](const auto& entry) { return entry.role == role; });
    };
    if (count(equipment_item_role) != 1 || count(equipment_layout_role) != 1 ||
        count(equipment_appearance_role) > 1) {
        return reject("invalid_equipment_reference",
                      "Equipment needs one item, one layout and at most one appearance.");
    }
    if (!names(data_.slots)) {
        return reject("invalid_equipment_slot",
                      "Equipment needs slots with unique, non-blank names.");
    }
    for (const auto& [name, minimum] : data_.requirements) {
        if (blank(name) || minimum < 0) {
            return reject("invalid_equipment_requirement",
                          "Requirements need a name and a minimum of at least 0.");
        }
    }
    for (const auto* stats : {&data_.modifiers, &data_.attack, &data_.protection}) {
        for (const auto& entry : *stats) {
            if (blank(entry.first)) {
                return reject("invalid_equipment_statistic", "Statistic names must not be blank.");
            }
        }
    }
    for (const auto& effect : data_.effects) {
        bool valid = !blank(effect.effect) &&
                     static_cast<std::size_t>(effect.trigger) < trigger_names.size();
        for (const auto& [name, value] : effect.parameters) {
            const auto* number = std::get_if<double>(&value);
            valid = valid && !blank(name) && (number == nullptr || std::isfinite(*number));
        }
        if (!valid) {
            return reject("invalid_equipment_effect",
                          "Effects need a name, a known trigger and valid parameters.");
        }
    }
    return Result<void>::success();
}

ValidationResult EquipmentValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    if (!asset.metadata().validate()) return result;
    auto valid = Result<void>::success();
    if (const auto* equipment = dynamic_cast<const EquipmentDefinition*>(&asset)) {
        valid = equipment->validate();
    } else if (const auto* layout = dynamic_cast<const EquipmentLayout*>(&asset)) {
        valid = layout->validate();
    }
    if (!valid) {
        auto found = message(asset.id(), "asset.equipment." + valid.error().code,
                             valid.error().message, "");
        if (asset.kind() == AssetKind::equipment_layout) found.object_type = "EquipmentLayout";
        result.add(std::move(found));
    }
    return result;
}

ValidationResult EquipmentReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    std::set<AssetId> equipped_items;
    for (const auto& asset : assets) {
        const auto* equipment = dynamic_cast<const EquipmentDefinition*>(asset.get());
        if (equipment == nullptr) continue;
        const auto report = [&](const char* code, std::string text, const char* field) {
            result.add(message(asset->id(), std::string("project.equipment.") + code,
                               std::move(text), field));
        };
        // Null if the role is unused or the asset is missing.
        const auto target = [&](const std::optional<AssetId>& id) -> Definition {
            if (!id) return nullptr;
            const auto found = registry.find(*id);
            return found ? found.value() : nullptr;
        };

        std::shared_ptr<const ItemDefinition> item;
        if (const auto found = target(equipment->item_id())) {
            item = std::dynamic_pointer_cast<const ItemDefinition>(found);
            if (!item) report("not_an_item", "The item asset is not an item.", "dependencies");
        }
        std::shared_ptr<const EquipmentLayout> layout;
        if (const auto found = target(equipment->layout_id())) {
            layout = std::dynamic_pointer_cast<const EquipmentLayout>(found);
            if (!layout) {
                report("not_a_layout", "The layout asset is not a layout.", "dependencies");
            }
        }
        if (const auto found = target(equipment->appearance_id());
            found && found->kind() != AssetKind::sprite &&
            found->kind() != AssetKind::animation) {
            report("invalid_appearance", "The appearance is not a sprite or animation.",
                   "dependencies");
        }
        if (item) {
            if (!equipped_items.insert(item->id()).second) {
                report("duplicate_item", "Another definition already equips this item.",
                       "dependencies");
            }
            const std::string& category = item->data().equipment;
            if (category.empty()) {
                report("unclassified_item", "The item has no equipment category.",
                       "dependencies");
            } else if (layout && !contains(layout->data().categories, category)) {
                report("unknown_category", "The layout has no category " + category + ".",
                       "dependencies");
            }
        }
        if (layout) {
            for (const auto& slot : equipment->data().slots) {
                if (!contains(layout->data().slots, slot)) {
                    report("unknown_slot", "The layout has no slot " + slot + ".",
                           "equipment.slots");
                }
            }
        }
    }
    for (const auto& asset : assets) {
        const auto* item = dynamic_cast<const ItemDefinition*>(asset.get());
        if (item == nullptr || item->data().equipment.empty() ||
            equipped_items.contains(item->id())) {
            continue;
        }
        auto found = message(item->id(), "project.equipment.undefined_item",
                             "The item has an equipment category but no equipment definition.",
                             "item.equipment");
        found.severity = ValidationSeverity::warning;
        found.object_type = "ItemDefinition";
        result.add(std::move(found));
    }
    return result;
}

AssetKind JsonEquipmentDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::equipment_definition;
}

Result<std::string> JsonEquipmentDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* equipment = dynamic_cast<const EquipmentDefinition*>(&definition);
    if (equipment == nullptr) {
        return Result<std::string>::failure(
            unreadable("The asset is not an equipment definition."));
    }
    if (const auto valid = equipment->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const EquipmentData& data = equipment->data();
    Json effects = Json::array();
    for (const auto& effect : data.effects) {
        effects.push_back(
            {{"trigger", trigger_names[static_cast<std::size_t>(effect.trigger)]},
             {"effect", effect.effect},
             {"parameters", write_properties(effect.parameters)}});
    }
    return write_document(definition, "equipment",
                          {{"slots", data.slots},
                           {"requirements", data.requirements},
                           {"modifiers", data.modifiers},
                           {"attack", data.attack},
                           {"protection", data.protection},
                           {"effects", std::move(effects)}});
}

Result<Definition> JsonEquipmentDefinitionCodec::deserialize(std::string_view serialized) const {
    return read_document<EquipmentDefinition, EquipmentData>(
        serialized, AssetKind::equipment_definition, "equipment",
        [](const Json& object, EquipmentData& data) {
            return read_names(object, "slots", data.slots) &&
                   read_stats(object, "requirements", data.requirements) &&
                   read_stats(object, "modifiers", data.modifiers) &&
                   read_stats(object, "attack", data.attack) &&
                   read_stats(object, "protection", data.protection) &&
                   read_effects(object, data.effects);
        });
}

AssetKind JsonEquipmentLayoutCodec::supported_kind() const noexcept {
    return AssetKind::equipment_layout;
}

Result<std::string> JsonEquipmentLayoutCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* layout = dynamic_cast<const EquipmentLayout*>(&definition);
    if (layout == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not an equipment layout."));
    }
    if (const auto valid = layout->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    return write_document(definition, "equipment_layout",
                          {{"slots", layout->data().slots},
                           {"categories", layout->data().categories}});
}

Result<Definition> JsonEquipmentLayoutCodec::deserialize(std::string_view serialized) const {
    return read_document<EquipmentLayout, EquipmentLayoutData>(
        serialized, AssetKind::equipment_layout, "equipment_layout",
        [](const Json& object, EquipmentLayoutData& data) {
            return read_names(object, "slots", data.slots) &&
                   read_names(object, "categories", data.categories);
        });
}

} // namespace retroforge::core
