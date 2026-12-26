#include <retroforge/engine/inventory.hpp>

#include <algorithm>
#include <limits>
#include <utility>
#include <iterator>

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
    return error("inventory.not_found", "No such stack or too few units.",
                 core::ErrorCategory::not_found);
}

// Totals stop at the largest value instead of wrapping.
std::uint64_t plus(std::uint64_t a, std::uint64_t b) {
    const auto most = std::numeric_limits<std::uint64_t>::max();
    return b > most - a ? most : a + b;
}

// Works on const and mutable stacks.
template <typename Stacks>
auto position(Stacks& stacks, const core::AssetId& instance_id) {
    return std::find_if(stacks.begin(), stacks.end(),
                        [&](const auto& stack) { return stack.instance_id == instance_id; });
}

} // namespace

core::Result<void> Inventory::check(const Stacks& stacks, const InventoryLimits& limits) const {
    if (stacks.size() > max_inventory_stacks ||
        (limits.max_stacks && stacks.size() > *limits.max_stacks)) {
        return reject("inventory.too_many_stacks", "Too many stacks.");
    }
    std::set<core::AssetId> seen;
    std::map<core::AssetId, std::uint64_t> held;
    std::uint64_t quantity = 0;
    std::uint64_t weight = 0;
    for (const auto& stack : stacks) {
        const auto item = core::find_item_definition(registry_, stack.definition_id);
        if (!item) return Done::failure(item.error());
        if (const auto valid = validate_item_instance(stack, *item.value()); !valid) return valid;
        if (!seen.insert(stack.instance_id).second) {
            return reject("inventory.duplicate_instance", "An instance can be held only once.");
        }
        const core::ItemData& data = item.value()->data();
        if (!limits.categories.empty() && !limits.categories.contains(data.category)) {
            return reject("inventory.category", "This category is not allowed.");
        }
        auto& units = held[stack.definition_id];
        units = plus(units, stack.quantity);
        const auto limit = limits.item_limits.find(stack.definition_id);
        if ((data.max_quantity != 0 && units > data.max_quantity) ||
            (limit != limits.item_limits.end() && units > limit->second)) {
            return reject("inventory.item_limit", "Too many units of this item.");
        }
        quantity = plus(quantity, stack.quantity);
        weight = plus(weight, std::uint64_t{stack.quantity} * data.weight);
    }
    if (limits.max_quantity && quantity > *limits.max_quantity) {
        return reject("inventory.too_many_items", "Too many units.");
    }
    if (limits.max_weight && weight > *limits.max_weight) {
        return reject("inventory.too_heavy", "Too much weight.");
    }
    return Done::success();
}

core::Result<void> Inventory::fill(Stacks& stacks, const ItemInstance& units,
                                   bool keep_identity) const {
    const auto item = core::find_item_definition(registry_, units.definition_id);
    if (!item) return Done::failure(item.error());
    if (const auto valid = item.value()->validate(); !valid) return valid;
    const std::uint32_t stack_limit = item.value()->data().stack_limit;

    std::uint32_t left = units.quantity;
    for (auto& stack : stacks) {
        if (stack.definition_id != units.definition_id || stack.durability != units.durability ||
            stack.quantity >= stack_limit) {
            continue;
        }
        const auto moved = std::min(left, stack_limit - stack.quantity);
        stack.quantity += moved;
        left -= moved;
        if (left == 0) return Done::success();
    }
    // Check before making the stacks, so a huge quantity cannot exhaust memory.
    const std::uint64_t needed = (std::uint64_t{left} + stack_limit - 1) / stack_limit;
    if (stacks.size() + needed > max_inventory_stacks) {
        return reject("inventory.too_many_stacks", "Too many stacks.");
    }
    while (left != 0) {
        ItemInstance stack = units;
        stack.quantity = std::min(left, stack_limit);
        if (!keep_identity) {
            const auto id = core::AssetId::generate();
            if (!id) return Done::failure(id.error());
            stack.instance_id = id.value();
        }
        keep_identity = false;
        left -= stack.quantity;
        stacks.push_back(stack);
    }
    return Done::success();
}

InventoryEvent Inventory::commit(Stacks stacks, InventoryLimits limits) {
    InventoryEvent event;
    event.limits_changed = limits != limits_;
    std::map<core::AssetId, const ItemInstance*> after;
    for (const auto& stack : stacks) after.emplace(stack.instance_id, &stack);
    for (const auto& stack : stacks_) {
        const auto found = after.find(stack.instance_id);
        if (found == after.end()) {
            event.changes.push_back({stack, std::nullopt});
            continue;
        }
        if (*found->second != stack) event.changes.push_back({stack, *found->second});
        after.erase(found);
    }
    for (const auto& stack : stacks) {
        if (after.contains(stack.instance_id)) event.changes.push_back({std::nullopt, stack});
    }
    // Nothing below can throw.
    stacks_.swap(stacks);
    std::swap(limits_, limits);
    return event;
}

void Inventory::notify(const InventoryEvent& event) const {
    if (event.changes.empty() && !event.limits_changed) return;
    // A copy, so the listener may replace itself.
    if (const Listener listener = listener_) listener(event);
}

core::Result<void> Inventory::apply(Stacks stacks) {
    if (const auto valid = check(stacks, limits_); !valid) return valid;
    notify(commit(std::move(stacks), limits_));
    return Done::success();
}

core::Result<void> Inventory::set_limits(InventoryLimits limits) {
    if (const auto valid = check(stacks_, limits); !valid) return valid;
    notify(commit(stacks_, std::move(limits)));
    return Done::success();
}

core::Result<void> Inventory::add(const ItemInstance& instance) {
    Stacks next = stacks_;
    next.push_back(instance);
    return apply(std::move(next));
}

core::Result<void> Inventory::add(const core::AssetId& definition_id, std::uint32_t quantity) {
    if (quantity == 0) return reject("inventory.quantity", "Quantity must be positive.");
    const auto item = core::find_item_definition(registry_, definition_id);
    if (!item) return Done::failure(item.error());
    ItemInstance units{{}, definition_id, quantity, std::nullopt};
    if (item.value()->data().max_durability != 0) {
        units.durability = item.value()->data().max_durability;
    }
    Stacks next = stacks_;
    if (const auto filled = fill(next, units, false); !filled) return filled;
    return apply(std::move(next));
}

core::Result<void> Inventory::remove(const core::AssetId& instance_id, std::uint32_t quantity) {
    if (quantity == 0) return reject("inventory.quantity", "Quantity must be positive.");
    Stacks next = stacks_;
    const auto stack = position(next, instance_id);
    if (stack == next.end() || quantity > stack->quantity) return Done::failure(missing());
    stack->quantity -= quantity;
    if (stack->quantity == 0) next.erase(stack);
    return apply(std::move(next));
}

core::Result<void> Inventory::remove_item(const core::AssetId& definition_id,
                                          std::uint32_t quantity) {
    if (quantity == 0) return reject("inventory.quantity", "Quantity must be positive.");
    if (count(definition_id) < quantity) return Done::failure(missing());
    Stacks next = stacks_;
    for (auto i = next.size(); i-- > 0 && quantity != 0;) {
        if (next[i].definition_id != definition_id) continue;
        const auto taken = std::min(quantity, next[i].quantity);
        next[i].quantity -= taken;
        quantity -= taken;
    }
    std::erase_if(next, [](const auto& stack) { return stack.quantity == 0; });
    return apply(std::move(next));
}

core::Result<void> Inventory::exchange(const core::AssetId& from_definition_id,
                                       std::uint32_t from_quantity,
                                       const core::AssetId& to_definition_id,
                                       std::uint32_t to_quantity) {
    if (from_quantity == 0 || to_quantity == 0) {
        return reject("inventory.quantity", "Quantity must be positive.");
    }
    // Remaking the same item would change identities and restore durability.
    if (from_definition_id == to_definition_id) {
        return reject("inventory.same_item", "An exchange needs two different items.");
    }
    if (count(from_definition_id) < from_quantity) return Done::failure(missing());
    const auto item = core::find_item_definition(registry_, to_definition_id);
    if (!item) return Done::failure(item.error());
    Stacks next = stacks_;
    for (auto i = next.size(); i-- > 0 && from_quantity != 0;) {
        if (next[i].definition_id != from_definition_id) continue;
        const auto taken = std::min(from_quantity, next[i].quantity);
        next[i].quantity -= taken;
        from_quantity -= taken;
    }
    std::erase_if(next, [](const auto& stack) { return stack.quantity == 0; });
    ItemInstance units{{}, to_definition_id, to_quantity, std::nullopt};
    if (item.value()->data().max_durability != 0) {
        units.durability = item.value()->data().max_durability;
    }
    if (const auto filled = fill(next, units, false); !filled) return filled;
    return apply(std::move(next));
}

const ItemInstance* Inventory::find(const core::AssetId& instance_id) const noexcept {
    const auto stack = position(stacks_, instance_id);
    return stack == stacks_.end() ? nullptr : &*stack;
}

std::vector<ItemInstance> Inventory::find_item(const core::AssetId& definition_id) const {
    Stacks found;
    std::copy_if(stacks_.begin(), stacks_.end(), std::back_inserter(found),
                 [&](const auto& stack) { return stack.definition_id == definition_id; });
    return found;
}

std::uint64_t Inventory::count(const core::AssetId& definition_id) const noexcept {
    std::uint64_t total = 0;
    for (const auto& stack : stacks_) {
        if (stack.definition_id == definition_id) total = plus(total, stack.quantity);
    }
    return total;
}

std::uint64_t Inventory::total_quantity() const noexcept {
    std::uint64_t total = 0;
    for (const auto& stack : stacks_) total = plus(total, stack.quantity);
    return total;
}

core::Result<std::uint64_t> Inventory::total_weight() const {
    std::uint64_t total = 0;
    for (const auto& stack : stacks_) {
        const auto item = core::find_item_definition(registry_, stack.definition_id);
        if (!item) return core::Result<std::uint64_t>::failure(item.error());
        total = plus(total, std::uint64_t{stack.quantity} * item.value()->data().weight);
    }
    return core::Result<std::uint64_t>::success(total);
}

core::Result<core::AssetId> Inventory::split(const core::AssetId& instance_id,
                                             std::uint32_t quantity) {
    using Split = core::Result<core::AssetId>;
    Stacks next = stacks_;
    const auto stack = position(next, instance_id);
    if (stack == next.end()) return Split::failure(missing());
    if (quantity == 0 || quantity >= stack->quantity) {
        return Split::failure(
            error("inventory.quantity", "A split must move some units and leave some."));
    }
    const auto id = core::AssetId::generate();
    if (!id) return Split::failure(id.error());
    ItemInstance part = *stack;
    part.instance_id = id.value();
    part.quantity = quantity;
    stack->quantity -= quantity;
    next.push_back(part);
    if (const auto done = apply(std::move(next)); !done) return Split::failure(done.error());
    return Split::success(part.instance_id);
}

core::Result<std::uint32_t> Inventory::merge(const core::AssetId& source_id,
                                             const core::AssetId& target_id) {
    using Merged = core::Result<std::uint32_t>;
    Stacks next = stacks_;
    const auto source = position(next, source_id);
    const auto target = position(next, target_id);
    if (source == next.end() || target == next.end()) return Merged::failure(missing());
    const auto item = core::find_item_definition(registry_, target->definition_id);
    if (!item) return Merged::failure(item.error());
    const auto stack_limit = item.value()->data().stack_limit;
    if (source == target || source->definition_id != target->definition_id ||
        source->durability != target->durability || target->quantity >= stack_limit) {
        return Merged::failure(error("inventory.cannot_merge", "These stacks cannot merge."));
    }
    const auto moved = std::min(source->quantity, stack_limit - target->quantity);
    target->quantity += moved;
    source->quantity -= moved;
    if (source->quantity == 0) next.erase(source);
    if (const auto done = apply(std::move(next)); !done) return Merged::failure(done.error());
    return Merged::success(moved);
}

core::Result<void> Inventory::transfer(Inventory& to, const core::AssetId& instance_id) {
    if (&to == this) return reject("inventory.same_inventory", "Source and destination match.");
    Stacks source = stacks_;
    const auto stack = position(source, instance_id);
    if (stack == source.end()) return Done::failure(missing());
    Stacks destination = to.stacks_;
    destination.push_back(*stack);
    source.erase(stack);
    if (const auto valid = to.check(destination, to.limits_); !valid) return valid;
    if (const auto valid = check(source, limits_); !valid) return valid;
    // Both are committed before either listener runs.
    InventoryLimits kept = limits_;
    InventoryLimits kept_to = to.limits_;
    const auto removed = commit(std::move(source), std::move(kept));
    const auto added = to.commit(std::move(destination), std::move(kept_to));
    notify(removed);
    to.notify(added);
    return Done::success();
}

core::Result<void> Inventory::transfer_quantity(Inventory& to, const core::AssetId& instance_id,
                                                std::uint32_t quantity) {
    if (&to == this) return reject("inventory.same_inventory", "Source and destination match.");
    if (quantity == 0) return reject("inventory.quantity", "Quantity must be positive.");
    Stacks source = stacks_;
    const auto stack = position(source, instance_id);
    if (stack == source.end() || quantity > stack->quantity) return Done::failure(missing());
    ItemInstance units = *stack;
    units.quantity = quantity;
    stack->quantity -= quantity;
    const bool emptied = stack->quantity == 0;
    if (emptied) source.erase(stack);
    Stacks destination = to.stacks_;
    if (const auto filled = to.fill(destination, units, emptied); !filled) return filled;
    if (const auto valid = to.check(destination, to.limits_); !valid) return valid;
    if (const auto valid = check(source, limits_); !valid) return valid;
    InventoryLimits kept = limits_;
    InventoryLimits kept_to = to.limits_;
    const auto removed = commit(std::move(source), std::move(kept));
    const auto added = to.commit(std::move(destination), std::move(kept_to));
    notify(removed);
    to.notify(added);
    return Done::success();
}

} // namespace retroforge::engine
