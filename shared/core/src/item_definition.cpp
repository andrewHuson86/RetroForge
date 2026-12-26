#include <retroforge/core/item_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_item", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

std::optional<AssetId> dependency(const AssetMetadata& metadata, std::string_view role) {
    for (const auto& entry : metadata.dependencies) {
        if (entry.role == role) return entry.asset_id;
    }
    return std::nullopt;
}

bool read_u32(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    // Non-negative integers parse as unsigned.
    if (it == object.end() || !it->is_number_unsigned()) return false;
    const auto number = it->get<std::uint64_t>();
    if (number > std::numeric_limits<std::uint32_t>::max()) return false;
    output = static_cast<std::uint32_t>(number);
    return true;
}

bool read_bool(const Json& object, const char* key, bool& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_boolean()) return false;
    output = it->get<bool>();
    return true;
}

bool read_string(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

bool read_properties(const Json& object, std::map<std::string, ItemProperty>& output) {
    const auto it = object.find("properties");
    if (it == object.end() || !it->is_object()) return false;
    for (const auto& [name, value] : it->items()) {
        if (value.is_boolean()) {
            output[name] = value.get<bool>();
        } else if (value.is_number_unsigned()) {
            const auto number = value.get<std::uint64_t>();
            if (number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
                return false;
            }
            output[name] = static_cast<std::int64_t>(number);
        } else if (value.is_number_integer()) {
            output[name] = value.get<std::int64_t>();
        } else if (value.is_number_float()) {
            output[name] = value.get<double>();
        } else if (value.is_string()) {
            output[name] = value.get<std::string>();
        } else {
            return false;
        }
    }
    return true;
}

bool read_data(const Json& item, ItemData& data) {
    return read_string(item, "category", data.category) &&
           read_u32(item, "value", data.value) && read_u32(item, "weight", data.weight) &&
           read_u32(item, "stack_limit", data.stack_limit) &&
           read_u32(item, "max_quantity", data.max_quantity) &&
           read_u32(item, "max_durability", data.max_durability) &&
           read_bool(item, "usable", data.usable) &&
           read_bool(item, "consumable", data.consumable) &&
           read_string(item, "equipment", data.equipment) &&
           read_bool(item, "quest_item", data.quest_item) &&
           read_properties(item, data.properties);
}

} // namespace

std::optional<AssetId> ItemDefinition::icon_id() const {
    return dependency(metadata(), item_icon_role);
}

std::optional<AssetId> ItemDefinition::sprite_id() const {
    return dependency(metadata(), item_sprite_role);
}

Result<void> ItemDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::item_definition) {
        return reject("invalid_asset_kind",
                      "An item definition must have the item_definition kind.");
    }
    for (const auto role : {item_icon_role, item_sprite_role}) {
        if (std::count_if(metadata().dependencies.begin(), metadata().dependencies.end(),
                          [role](const auto& entry) { return entry.role == role; }) > 1) {
            return reject("invalid_item_sprite",
                          "An item has at most one icon and one sprite dependency.");
        }
    }
    if (blank(data_.category)) {
        return reject("invalid_item_category", "An item needs a category.");
    }
    if (!data_.equipment.empty() && blank(data_.equipment)) {
        return reject("invalid_item_equipment", "Equipment must be empty or not blank.");
    }
    if (data_.stack_limit == 0 ||
        (data_.max_quantity != 0 && data_.stack_limit > data_.max_quantity)) {
        return reject("invalid_item_stack",
                      "Stack limit must be positive and no larger than a set maximum quantity.");
    }
    if (data_.max_durability != 0 && data_.stack_limit != 1) {
        return reject("invalid_item_durability", "An item with durability cannot stack.");
    }
    for (const auto& [name, value] : data_.properties) {
        const auto* number = std::get_if<double>(&value);
        if (blank(name) || (number && !std::isfinite(*number))) {
            return reject("invalid_item_property",
                          "Property names must not be blank and numbers must be finite.");
        }
    }
    return Result<void>::success();
}

Result<std::shared_ptr<const ItemDefinition>> find_item_definition(
    const AssetRegistry& registry, const AssetId& id) {
    using Found = Result<std::shared_ptr<const ItemDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto item = std::dynamic_pointer_cast<const ItemDefinition>(asset.value());
    if (!item) {
        return Found::failure({ErrorCategory::invalid_argument, "not_an_item",
                               "The asset is not an item definition."});
    }
    return Found::success(std::move(item));
}

ValidationResult ItemDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* item = dynamic_cast<const ItemDefinition*>(&asset);
    if (item == nullptr || !item->metadata().validate()) return result;
    if (const auto valid = item->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.item." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = item->id();
        message.object_type = "ItemDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult ItemReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        if (asset->kind() != AssetKind::item_definition) continue;
        for (const auto& entry : asset->metadata().dependencies) {
            if (entry.role != item_icon_role && entry.role != item_sprite_role) continue;
            const auto target = registry.find(entry.asset_id);
            if (!target || target.value()->kind() == AssetKind::sprite) continue;
            ValidationMessage message;
            message.code = "project.item.not_a_sprite";
            message.message =
                "Item " + entry.role + " asset " + entry.asset_id.to_string() + " is not a sprite.";
            message.asset_id = asset->id();
            message.object_type = "AssetDependency";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonItemDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::item_definition;
}

Result<std::string> JsonItemDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* item = dynamic_cast<const ItemDefinition*>(&definition);
    if (item == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not an item definition."));
    }
    if (const auto valid = item->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::item_definition}.serialize(definition);
    if (!envelope) return envelope;

    const ItemData& data = item->data();
    Json properties = Json::object();
    for (const auto& [name, value] : data.properties) {
        std::visit([&](const auto& held) { properties[name] = held; }, value);
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["item"] = {{"category", data.category},
                                 {"value", data.value},
                                 {"weight", data.weight},
                                 {"stack_limit", data.stack_limit},
                                 {"max_quantity", data.max_quantity},
                                 {"max_durability", data.max_durability},
                                 {"usable", data.usable},
                                 {"consumable", data.consumable},
                                 {"equipment", data.equipment},
                                 {"quest_item", data.quest_item},
                                 {"properties", std::move(properties)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Item text is not valid UTF-8."));
    }
}

Result<Definition> JsonItemDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::item_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("item");
    ItemData data;
    if (object == asset.end() || !object->is_object() || !read_data(*object, data)) {
        return Result<Definition>::failure(unreadable("An item field is missing or invalid."));
    }
    auto item = std::make_shared<ItemDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = item->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(item));
}

} // namespace retroforge::core
