#pragma once

#include <retroforge/core/item_definition.hpp>

#include <cstdint>
#include <optional>

namespace retroforge::engine {

// One particular item, or one stack of them. Runtime state only: it names its
// definition by ID and never changes it.
struct ItemInstance {
    core::AssetId instance_id; // Unique identity of this instance.
    core::AssetId definition_id;
    std::uint32_t quantity{1};
    std::optional<std::uint32_t> durability; // Set if the definition has durability.

    friend bool operator==(const ItemInstance&, const ItemInstance&) = default;
};

// Checks the identity, definition, stack size and durability.
[[nodiscard]] core::Result<void> validate_item_instance(
    const ItemInstance& instance, const core::ItemDefinition& definition);

// A new instance with a generated identity and full durability.
[[nodiscard]] core::Result<ItemInstance> create_item_instance(
    const core::ItemDefinition& definition, std::uint32_t quantity = 1);

} // namespace retroforge::engine
