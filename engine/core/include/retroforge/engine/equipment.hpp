#pragma once

#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/engine/inventory.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace retroforge::engine {

// What the game currently forbids wearing.
struct EquipmentRestrictions {
    std::set<std::string> blocked_slots;
    std::set<std::string> blocked_categories;

    friend bool operator==(const EquipmentRestrictions&, const EquipmentRestrictions&) = default;
};

// One item was put on (equip) or taken off (unequip).
struct EquipmentEvent {
    core::EquipmentTrigger trigger{core::EquipmentTrigger::equip};
    std::string slot;
    ItemInstance item;
};

// Totals over everything worn. Broken items (durability 0) add only weight.
struct EquipmentSummary {
    core::EquipmentStats modifiers;
    core::EquipmentStats attack;
    core::EquipmentStats protection;
    std::uint64_t weight{};
};

// The items one wearer has on, one unit per slot of a layout. An item is either
// here or in an inventory: every operation either succeeds completely or changes
// neither. The registry must outlive this object. Not thread safe.
class Equipment {
public:
    // Called once per event after the change is complete, an unequip before an
    // equip. It must not throw or destroy an object taking part.
    using Listener = std::function<void(const EquipmentEvent&)>;

    Equipment(const core::AssetRegistry& registry, core::AssetId layout_id)
        : registry_(registry), layout_id_(std::move(layout_id)) {}
    Equipment(const Equipment&) = delete; // A copy would duplicate items.
    Equipment& operator=(const Equipment&) = delete;

    void set_listener(Listener listener) { listener_ = std::move(listener); }
    [[nodiscard]] const core::AssetId& layout_id() const noexcept { return layout_id_; }

    // Fails if something worn is forbidden by the new restrictions.
    [[nodiscard]] core::Result<void> set_restrictions(EquipmentRestrictions restrictions);
    [[nodiscard]] const EquipmentRestrictions& restrictions() const noexcept {
        return restrictions_;
    }

    // Moves one unit of a stack into an empty slot. The attributes are the
    // wearer's own, without equipment modifiers; a missing one counts as 0. A
    // unit taken from a larger stack gets a new identity.
    [[nodiscard]] core::Result<void> equip(Inventory& from, const core::AssetId& instance_id,
                                           const std::string& slot,
                                           const core::EquipmentStats& attributes);
    // As equip, for an occupied slot: the worn item goes back to the inventory.
    [[nodiscard]] core::Result<void> swap(Inventory& from, const core::AssetId& instance_id,
                                          const std::string& slot,
                                          const core::EquipmentStats& attributes);
    [[nodiscard]] core::Result<void> unequip(const std::string& slot, Inventory& to);

    // Records wear or repair of a worn item that has durability.
    [[nodiscard]] core::Result<void> set_durability(const std::string& slot,
                                                    std::uint32_t durability);

    // Null if the slot is empty. Valid until the next change.
    [[nodiscard]] const ItemInstance* find(const std::string& slot) const noexcept;
    // Worn items by slot.
    [[nodiscard]] const std::map<std::string, ItemInstance>& items() const noexcept {
        return items_;
    }
    // The definition that makes an item wearable in this layout.
    [[nodiscard]] core::Result<std::shared_ptr<const core::EquipmentDefinition>> definition_for(
        const core::AssetId& item_id) const;
    // Fails if a worn item's definitions are no longer in the registry.
    [[nodiscard]] core::Result<EquipmentSummary> summary() const;

    // The restrictions and worn items as JSON.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces them with saved ones, without events. Fails, changing nothing, if
    // a saved item does not fit the layout or is also in holder, the wearer's
    // inventory. Requirements are not checked again.
    [[nodiscard]] core::Result<void> load(std::string_view serialized, const Inventory& holder);

private:
    [[nodiscard]] core::Result<void> put_on(Inventory& from, const core::AssetId& instance_id,
                                            const std::string& slot,
                                            const core::EquipmentStats& attributes,
                                            bool replace);
    void notify(const EquipmentEvent& event) const;

    const core::AssetRegistry& registry_;
    core::AssetId layout_id_;
    EquipmentRestrictions restrictions_;
    std::map<std::string, ItemInstance> items_;
    Listener listener_;
};

} // namespace retroforge::engine
