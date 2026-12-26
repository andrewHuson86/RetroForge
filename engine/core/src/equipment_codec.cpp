#include <retroforge/engine/equipment.hpp>

#include <algorithm>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Json = nlohmann::ordered_json;
using Done = core::Result<void>;

core::Error unreadable(const char* message) {
    return {core::ErrorCategory::serialization, "equipment.invalid_document", message};
}

bool read_id(const Json& object, const char* key, core::AssetId& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    const auto id = core::AssetId::parse(it->get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read_names(const Json& object, const char* key, std::set<std::string>& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_array()) return false;
    for (const auto& value : *it) {
        if (!value.is_string()) return false;
        output.insert(value.get<std::string>());
    }
    return true;
}

// A worn entry is always one unit.
bool read_worn(const Json& object, ItemInstance& item) {
    if (!object.is_object() || !read_id(object, "instance_id", item.instance_id) ||
        !read_id(object, "definition_id", item.definition_id)) {
        return false;
    }
    item.quantity = 1;
    const auto durability = object.find("durability");
    if (durability == object.end()) return true;
    if (!durability->is_number_unsigned() ||
        durability->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    item.durability = durability->get<std::uint32_t>();
    return true;
}

} // namespace

core::Result<std::string> Equipment::serialize() const {
    Json items = Json::object();
    for (const auto& [slot, worn] : items_) {
        Json item = {{"instance_id", worn.instance_id.to_string()},
                     {"definition_id", worn.definition_id.to_string()}};
        if (worn.durability) item["durability"] = *worn.durability;
        items[slot] = std::move(item);
    }
    const Json document = {
        {"format_version", 1},
        {"equipment",
         {{"blocked_slots", restrictions_.blocked_slots},
          {"blocked_categories", restrictions_.blocked_categories},
          {"items", items}}}};
    try {
        return core::Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return core::Result<std::string>::failure(unreadable("Text is not valid UTF-8."));
    }
}

core::Result<void> Equipment::load(std::string_view serialized, const Inventory& holder) {
    const auto bad = [] {
        return Done::failure(unreadable("The equipment document is invalid."));
    };
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("equipment")) {
        return bad();
    }
    const Json& equipment = document["equipment"];
    EquipmentRestrictions restrictions;
    if (!equipment.is_object() ||
        !read_names(equipment, "blocked_slots", restrictions.blocked_slots) ||
        !read_names(equipment, "blocked_categories", restrictions.blocked_categories) ||
        !equipment.contains("items") || !equipment["items"].is_object()) {
        return bad();
    }

    const auto asset = registry_.find(layout_id_);
    if (!asset) return Done::failure(asset.error());
    const auto layout = std::dynamic_pointer_cast<const core::EquipmentLayout>(asset.value());
    if (!layout) return bad();
    const auto has = [](const std::vector<std::string>& list, const std::string& name) {
        return std::find(list.begin(), list.end(), name) != list.end();
    };

    std::map<std::string, ItemInstance> items;
    std::set<core::AssetId> instances;
    for (const auto& [slot, value] : equipment["items"].items()) {
        ItemInstance worn;
        if (!read_worn(value, worn)) return bad();
        const auto item = core::find_item_definition(registry_, worn.definition_id);
        if (!item) return Done::failure(item.error());
        if (const auto valid = validate_item_instance(worn, *item.value()); !valid) return valid;
        const auto definition = definition_for(worn.definition_id);
        if (!definition) return Done::failure(definition.error());
        const std::string& category = item.value()->data().equipment;
        if (!has(layout->data().slots, slot) || !has(layout->data().categories, category) ||
            !has(definition.value()->data().slots, slot) ||
            restrictions.blocked_slots.contains(slot) ||
            restrictions.blocked_categories.contains(category)) {
            return Done::failure(unreadable("A worn item is not allowed in its slot."));
        }
        if (!instances.insert(worn.instance_id).second ||
            holder.find(worn.instance_id) != nullptr) {
            return Done::failure(unreadable("An item instance is in two places."));
        }
        items.emplace(slot, worn);
    }
    restrictions_ = std::move(restrictions);
    items_.swap(items);
    return Done::success();
}

} // namespace retroforge::engine
