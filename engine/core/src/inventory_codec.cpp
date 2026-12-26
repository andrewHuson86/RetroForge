#include <retroforge/engine/inventory.hpp>

#include <limits>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Json = nlohmann::ordered_json;

core::Error unreadable(const char* message) {
    return {core::ErrorCategory::serialization, "inventory.invalid_document", message};
}

// Non-negative integers parse as unsigned.
template <typename Number>
bool read_number(const Json& value, Number& output) {
    if (!value.is_number_unsigned()) return false;
    const auto number = value.get<std::uint64_t>();
    if (number > std::numeric_limits<Number>::max()) return false;
    output = static_cast<Number>(number);
    return true;
}

// An absent member leaves the value unset.
template <typename Number>
bool read_optional(const Json& object, const char* key, std::optional<Number>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    Number number{};
    if (!read_number(*it, number)) return false;
    output = number;
    return true;
}

bool read_id(const Json& value, core::AssetId& output) {
    if (!value.is_string()) return false;
    const auto id = core::AssetId::parse(value.get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read_limits(const Json& object, InventoryLimits& limits) {
    if (!object.is_object() || !read_optional(object, "max_stacks", limits.max_stacks) ||
        !read_optional(object, "max_quantity", limits.max_quantity) ||
        !read_optional(object, "max_weight", limits.max_weight)) {
        return false;
    }
    const auto categories = object.find("categories");
    const auto items = object.find("item_limits");
    if (categories == object.end() || !categories->is_array() || items == object.end() ||
        !items->is_object()) {
        return false;
    }
    for (const auto& category : *categories) {
        if (!category.is_string()) return false;
        limits.categories.insert(category.get<std::string>());
    }
    for (const auto& [name, value] : items->items()) {
        core::AssetId id;
        std::uint32_t most{};
        if (!read_id(Json(name), id) || !read_number(value, most) ||
            !limits.item_limits.emplace(id, most).second) {
            return false;
        }
    }
    return true;
}

bool read_stack(const Json& object, ItemInstance& stack) {
    if (!object.is_object() || !object.contains("instance_id") ||
        !object.contains("definition_id") || !object.contains("quantity")) {
        return false;
    }
    return read_id(object["instance_id"], stack.instance_id) &&
           read_id(object["definition_id"], stack.definition_id) &&
           read_number(object["quantity"], stack.quantity) &&
           read_optional(object, "durability", stack.durability);
}

} // namespace

core::Result<std::string> Inventory::serialize() const {
    Json limits = Json::object();
    if (limits_.max_stacks) limits["max_stacks"] = *limits_.max_stacks;
    if (limits_.max_quantity) limits["max_quantity"] = *limits_.max_quantity;
    if (limits_.max_weight) limits["max_weight"] = *limits_.max_weight;
    limits["categories"] = limits_.categories;
    limits["item_limits"] = Json::object();
    for (const auto& [id, most] : limits_.item_limits) limits["item_limits"][id.to_string()] = most;

    Json items = Json::array();
    for (const auto& stack : stacks_) {
        Json item = {{"instance_id", stack.instance_id.to_string()},
                     {"definition_id", stack.definition_id.to_string()},
                     {"quantity", stack.quantity}};
        if (stack.durability) item["durability"] = *stack.durability;
        items.push_back(std::move(item));
    }
    const Json document = {{"format_version", 1},
                           {"inventory", {{"limits", limits}, {"items", items}}}};
    try {
        return core::Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return core::Result<std::string>::failure(unreadable("Text is not valid UTF-8."));
    }
}

core::Result<void> Inventory::load(std::string_view serialized) {
    const auto bad = [] {
        return core::Result<void>::failure(unreadable("The inventory document is invalid."));
    };
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("inventory")) {
        return bad();
    }
    const Json& inventory = document["inventory"];
    if (!inventory.is_object() || !inventory.contains("limits") || !inventory.contains("items") ||
        !inventory["items"].is_array() || inventory["items"].size() > max_inventory_stacks) {
        return bad();
    }
    InventoryLimits limits;
    if (!read_limits(inventory["limits"], limits)) return bad();
    Stacks stacks;
    for (const auto& item : inventory["items"]) {
        ItemInstance stack;
        if (!read_stack(item, stack)) return bad();
        stacks.push_back(stack);
    }
    if (const auto valid = check(stacks, limits); !valid) return valid;
    notify(commit(std::move(stacks), std::move(limits)));
    return core::Result<void>::success();
}

} // namespace retroforge::engine
