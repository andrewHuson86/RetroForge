#include <retroforge/engine/item.hpp>

namespace retroforge::engine {
namespace {

core::Result<void> reject(const char* code, const char* message) {
    return core::Result<void>::failure(
        {core::ErrorCategory::invalid_argument, code, message});
}

} // namespace

core::Result<void> validate_item_instance(
    const ItemInstance& instance, const core::ItemDefinition& definition) {
    if (const auto valid = definition.validate(); !valid) return valid;
    if (instance.instance_id.is_null()) {
        return reject("invalid_item_instance_id", "An item instance needs an identity.");
    }
    if (instance.definition_id != definition.id()) {
        return reject("item_definition_mismatch", "The instance names another definition.");
    }
    const core::ItemData& data = definition.data();
    if (instance.quantity == 0 || instance.quantity > data.stack_limit) {
        return reject("invalid_item_quantity",
                      "Quantity must be between 1 and the stack limit.");
    }
    if (instance.durability.has_value() != (data.max_durability != 0) ||
        (instance.durability && *instance.durability > data.max_durability)) {
        return reject("invalid_item_durability",
                      "Durability must be set, within the maximum, only for durable items.");
    }
    return core::Result<void>::success();
}

core::Result<ItemInstance> create_item_instance(
    const core::ItemDefinition& definition, std::uint32_t quantity) {
    const auto id = core::AssetId::generate();
    if (!id) return core::Result<ItemInstance>::failure(id.error());
    ItemInstance instance{id.value(), definition.id(), quantity, std::nullopt};
    if (definition.data().max_durability != 0) {
        instance.durability = definition.data().max_durability;
    }
    if (const auto valid = validate_item_instance(instance, definition); !valid) {
        return core::Result<ItemInstance>::failure(valid.error());
    }
    return core::Result<ItemInstance>::success(instance);
}

} // namespace retroforge::engine
