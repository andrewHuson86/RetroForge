#include <retroforge/engine/equipment.hpp>

#include <algorithm>
#include <limits>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;

core::Error error(const char* code, const char* message,
                  core::ErrorCategory category = core::ErrorCategory::invalid_argument) {
    return {category, code, message};
}

Done reject(const char* code, const char* message) {
    return Done::failure(error(code, message));
}

core::Error missing() {
    return error("equipment.not_found", "No such stack or worn item.",
                 core::ErrorCategory::not_found);
}

// Totals stop at the limits instead of overflowing.
void add(core::EquipmentStats& totals, const core::EquipmentStats& values) {
    using Limits = std::numeric_limits<std::int64_t>;
    for (const auto& [name, value] : values) {
        auto& total = totals[name];
        if (value > 0 && total > Limits::max() - value) {
            total = Limits::max();
        } else if (value < 0 && total < Limits::min() - value) {
            total = Limits::min();
        } else {
            total += value;
        }
    }
}

} // namespace

core::Result<std::shared_ptr<const core::EquipmentDefinition>> Equipment::definition_for(
    const core::AssetId& item_id) const {
    using Found = core::Result<std::shared_ptr<const core::EquipmentDefinition>>;
    std::shared_ptr<const core::EquipmentDefinition> found;
    for (const auto& asset : registry_.enumerate()) {
        auto equipment = std::dynamic_pointer_cast<const core::EquipmentDefinition>(asset);
        if (!equipment || equipment->item_id() != item_id ||
            equipment->layout_id() != layout_id_) {
            continue;
        }
        if (found) {
            return Found::failure(error("equipment.ambiguous_definition",
                                        "Two definitions equip this item."));
        }
        found = std::move(equipment);
    }
    if (!found) {
        return Found::failure(
            error("equipment.not_equipment", "The item cannot be worn in this layout."));
    }
    if (const auto valid = found->validate(); !valid) return Found::failure(valid.error());
    return Found::success(std::move(found));
}

core::Result<void> Equipment::set_restrictions(EquipmentRestrictions restrictions) {
    for (const auto& [slot, worn] : items_) {
        const auto item = core::find_item_definition(registry_, worn.definition_id);
        if (!item) return Done::failure(item.error());
        if (restrictions.blocked_slots.contains(slot) ||
            restrictions.blocked_categories.contains(item.value()->data().equipment)) {
            return reject("equipment.restricted", "A worn item would be forbidden.");
        }
    }
    restrictions_ = std::move(restrictions);
    return Done::success();
}

core::Result<void> Equipment::equip(Inventory& from, const core::AssetId& instance_id,
                                    const std::string& slot,
                                    const core::EquipmentStats& attributes) {
    return put_on(from, instance_id, slot, attributes, false);
}

core::Result<void> Equipment::swap(Inventory& from, const core::AssetId& instance_id,
                                   const std::string& slot,
                                   const core::EquipmentStats& attributes) {
    return put_on(from, instance_id, slot, attributes, true);
}

core::Result<void> Equipment::put_on(Inventory& from, const core::AssetId& instance_id,
                                     const std::string& slot,
                                     const core::EquipmentStats& attributes, bool replace) {
    const auto asset = registry_.find(layout_id_);
    if (!asset) return Done::failure(asset.error());
    const auto layout = std::dynamic_pointer_cast<const core::EquipmentLayout>(asset.value());
    if (!layout) return reject("equipment.not_a_layout", "The layout asset is not a layout.");
    if (const auto valid = layout->validate(); !valid) return valid;
    const auto has = [](const std::vector<std::string>& list, const std::string& name) {
        return std::find(list.begin(), list.end(), name) != list.end();
    };
    if (!has(layout->data().slots, slot)) {
        return reject("equipment.unknown_slot", "The layout has no such slot.");
    }
    const bool occupied = items_.contains(slot);
    if (!replace && occupied) return reject("equipment.slot_occupied", "The slot is in use.");
    if (replace && !occupied) return reject("equipment.slot_empty", "There is nothing to swap.");

    const ItemInstance* stack = from.find(instance_id);
    if (stack == nullptr) return Done::failure(missing());
    ItemInstance worn = *stack;
    const auto item = core::find_item_definition(registry_, worn.definition_id);
    if (!item) return Done::failure(item.error());
    const auto definition = definition_for(worn.definition_id);
    if (!definition) return Done::failure(definition.error());
    const std::string& category = item.value()->data().equipment;
    if (!has(layout->data().categories, category)) {
        return reject("equipment.unknown_category", "The layout does not allow this category.");
    }
    if (!has(definition.value()->data().slots, slot)) {
        return reject("equipment.wrong_slot", "The item does not fit this slot.");
    }
    if (restrictions_.blocked_slots.contains(slot) ||
        restrictions_.blocked_categories.contains(category)) {
        return reject("equipment.restricted", "This is currently forbidden.");
    }
    for (const auto& [name, minimum] : definition.value()->data().requirements) {
        const auto value = attributes.find(name);
        if ((value == attributes.end() ? 0 : value->second) < minimum) {
            return reject("equipment.requirement", "A requirement is not met.");
        }
    }

    // Build both new states before changing either.
    Inventory::Stacks stacks = from.stacks_;
    const auto source = std::find_if(stacks.begin(), stacks.end(), [&](const auto& entry) {
        return entry.instance_id == instance_id;
    });
    if (source->quantity == 1) {
        stacks.erase(source);
    } else {
        const auto id = core::AssetId::generate();
        if (!id) return Done::failure(id.error());
        --source->quantity;
        worn.instance_id = id.value();
        worn.quantity = 1;
    }
    for (const auto& [name, other] : items_) {
        if (other.instance_id == worn.instance_id) {
            return reject("equipment.duplicate_instance", "This instance is already worn.");
        }
    }
    auto items = items_;
    std::vector<EquipmentEvent> events;
    if (occupied) {
        const ItemInstance& old = items.at(slot);
        if (const auto filled = from.fill(stacks, old, true); !filled) return filled;
        events.push_back({core::EquipmentTrigger::unequip, slot, old});
    }
    events.push_back({core::EquipmentTrigger::equip, slot, worn});
    items.insert_or_assign(slot, worn);
    if (const auto valid = from.check(stacks, from.limits_); !valid) return valid;

    // commit() changes nothing if it throws, and the swap cannot throw.
    const auto changed = from.commit(std::move(stacks), InventoryLimits{from.limits_});
    items_.swap(items);
    from.notify(changed);
    for (const auto& event : events) notify(event);
    return Done::success();
}

core::Result<void> Equipment::unequip(const std::string& slot, Inventory& to) {
    const auto worn = items_.find(slot);
    if (worn == items_.end()) return Done::failure(missing());
    const EquipmentEvent event{core::EquipmentTrigger::unequip, slot, worn->second};
    Inventory::Stacks stacks = to.stacks_;
    if (const auto filled = to.fill(stacks, event.item, true); !filled) return filled;
    if (const auto valid = to.check(stacks, to.limits_); !valid) return valid;
    const auto changed = to.commit(std::move(stacks), InventoryLimits{to.limits_});
    items_.erase(worn);
    to.notify(changed);
    notify(event);
    return Done::success();
}

core::Result<void> Equipment::set_durability(const std::string& slot, std::uint32_t durability) {
    const auto worn = items_.find(slot);
    if (worn == items_.end()) return Done::failure(missing());
    const auto item = core::find_item_definition(registry_, worn->second.definition_id);
    if (!item) return Done::failure(item.error());
    ItemInstance changed = worn->second;
    changed.durability = durability;
    if (const auto valid = validate_item_instance(changed, *item.value()); !valid) return valid;
    worn->second.durability = changed.durability;
    return Done::success();
}

const ItemInstance* Equipment::find(const std::string& slot) const noexcept {
    const auto worn = items_.find(slot);
    return worn == items_.end() ? nullptr : &worn->second;
}

core::Result<EquipmentSummary> Equipment::summary() const {
    using Summary = core::Result<EquipmentSummary>;
    EquipmentSummary totals;
    for (const auto& [slot, worn] : items_) {
        const auto item = core::find_item_definition(registry_, worn.definition_id);
        if (!item) return Summary::failure(item.error());
        const auto definition = definition_for(worn.definition_id);
        if (!definition) return Summary::failure(definition.error());
        totals.weight += item.value()->data().weight;
        if (worn.durability == 0u) continue;
        add(totals.modifiers, definition.value()->data().modifiers);
        add(totals.attack, definition.value()->data().attack);
        add(totals.protection, definition.value()->data().protection);
    }
    return Summary::success(std::move(totals));
}

void Equipment::notify(const EquipmentEvent& event) const {
    // A copy, so the listener may replace itself.
    if (const Listener listener = listener_) listener(event);
}

} // namespace retroforge::engine
