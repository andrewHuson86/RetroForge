#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/item.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// Safety bound on the stacks of any inventory, including an unlimited one.
inline constexpr std::size_t max_inventory_stacks = 65536;

// Capacity restrictions. The default is unlimited. A definition's max_quantity
// applies to every inventory as well.
struct InventoryLimits {
    std::optional<std::uint32_t> max_stacks;
    std::optional<std::uint64_t> max_quantity; // Total units of all items.
    std::optional<std::uint64_t> max_weight;
    std::set<std::string> categories; // Allowed categories; empty allows all.
    // Most units of one item definition; 0 forbids the item.
    std::map<core::AssetId, std::uint32_t> item_limits;

    friend bool operator==(const InventoryLimits&, const InventoryLimits&) = default;
};

// One stack before and after an operation. No "before" means it was added, no
// "after" means it was removed.
struct InventoryChange {
    std::optional<ItemInstance> before;
    std::optional<ItemInstance> after;
};

struct InventoryEvent {
    std::vector<InventoryChange> changes;
    bool limits_changed{};
};

// Item stacks held by one owner. Every operation either succeeds completely or
// changes nothing. The registry must outlive the inventory. Not thread safe.
class Inventory {
public:
    // Called after each successful change. It must not throw, and must not
    // destroy an inventory taking part in the operation.
    using Listener = std::function<void(const InventoryEvent&)>;

    explicit Inventory(const core::AssetRegistry& registry) : registry_(registry) {}
    Inventory(const Inventory&) = delete; // A copy would duplicate items.
    Inventory& operator=(const Inventory&) = delete;

    void set_listener(Listener listener) { listener_ = std::move(listener); }

    // Fails if the current contents do not fit the new limits.
    [[nodiscard]] core::Result<void> set_limits(InventoryLimits limits);
    [[nodiscard]] const InventoryLimits& limits() const noexcept { return limits_; }

    // Adds this instance as its own stack, keeping its identity and durability.
    [[nodiscard]] core::Result<void> add(const ItemInstance& instance);
    // Fills existing stacks, then makes new ones with full durability.
    [[nodiscard]] core::Result<void> add(const core::AssetId& definition_id,
                                         std::uint32_t quantity);

    // Removes units from one stack; the stack goes when it is emptied.
    [[nodiscard]] core::Result<void> remove(const core::AssetId& instance_id,
                                            std::uint32_t quantity);
    // Removes units of an item, taking from the newest stacks first.
    [[nodiscard]] core::Result<void> remove_item(const core::AssetId& definition_id,
                                                 std::uint32_t quantity);

    // Removes units of one item and adds units of another as one operation.
    // Fails if both are the same item.
    [[nodiscard]] core::Result<void> exchange(const core::AssetId& from_definition_id,
                                              std::uint32_t from_quantity,
                                              const core::AssetId& to_definition_id,
                                              std::uint32_t to_quantity);

    // Null if there is no such stack. Valid until the next change.
    [[nodiscard]] const ItemInstance* find(const core::AssetId& instance_id) const noexcept;
    [[nodiscard]] std::vector<ItemInstance> find_item(const core::AssetId& definition_id) const;
    [[nodiscard]] std::uint64_t count(const core::AssetId& definition_id) const noexcept;
    [[nodiscard]] const std::vector<ItemInstance>& stacks() const noexcept { return stacks_; }
    [[nodiscard]] std::uint64_t total_quantity() const noexcept;
    // Fails if a held item's definition is no longer in the registry.
    [[nodiscard]] core::Result<std::uint64_t> total_weight() const;

    // Moves units into a new stack and returns its ID. Some must stay behind.
    [[nodiscard]] core::Result<core::AssetId> split(const core::AssetId& instance_id,
                                                    std::uint32_t quantity);
    // Moves as many units as fit from one stack into another of the same item.
    // Returns the number moved; fails if none can be.
    [[nodiscard]] core::Result<std::uint32_t> merge(const core::AssetId& source_id,
                                                    const core::AssetId& target_id);

    // Moves a whole stack to another inventory as it is.
    [[nodiscard]] core::Result<void> transfer(Inventory& to, const core::AssetId& instance_id);
    // Moves units of one stack, filling the destination's stacks first. Any
    // remainder is a new stack there, with the same identity if the source
    // stack was emptied.
    [[nodiscard]] core::Result<void> transfer_quantity(Inventory& to,
                                                       const core::AssetId& instance_id,
                                                       std::uint32_t quantity);

    // The limits and stacks as JSON.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces the limits and stacks with saved ones.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    friend class Equipment;       // Moves units in and out atomically.
    friend class CraftingService; // Changes several inventories atomically.

    using Stacks = std::vector<ItemInstance>;

    [[nodiscard]] core::Result<void> check(const Stacks& stacks,
                                           const InventoryLimits& limits) const;
    [[nodiscard]] core::Result<void> fill(Stacks& stacks, const ItemInstance& units,
                                          bool keep_identity) const;
    [[nodiscard]] core::Result<void> apply(Stacks stacks);
    // Commits checked state and returns what changed. notify() reports it.
    [[nodiscard]] InventoryEvent commit(Stacks stacks, InventoryLimits limits);
    void notify(const InventoryEvent& event) const;

    const core::AssetRegistry& registry_;
    InventoryLimits limits_;
    Stacks stacks_;
    Listener listener_;
};

} // namespace retroforge::engine
