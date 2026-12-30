#include <retroforge/engine/inventory_ui.hpp>

#include <retroforge/core/asset_registry.hpp>

#include <utility>

namespace retroforge::engine {
namespace {

core::Result<void> rejected(const char* message)
{
    return core::Result<void>::failure(
        {core::ErrorCategory::invalid_argument, "ui.inventory.rejected", message});
}

std::string limited(std::uint64_t value, const std::optional<std::uint64_t>& most)
{
    return std::to_string(value) + (most ? "/" + std::to_string(*most) : "");
}

} // namespace

std::string InventoryUi::name_of(const core::AssetId& definition_id) const
{
    const auto found = registry_.find(definition_id);
    return found ? found.value()->metadata().display_name : "?";
}

std::vector<std::string> InventoryUi::slots() const
{
    const auto found = registry_.find(character_.equipment().layout_id());
    if (!found) return {};
    const auto layout = std::dynamic_pointer_cast<const core::EquipmentLayout>(found.value());
    return layout ? layout->data().slots : std::vector<std::string>{};
}

void InventoryUi::handle(const UiEvent& event)
{
    if (event.type != UiEvent::Type::activated) return;
    if (event.screen == "inventory") {
        status_.clear();
        if (event.element == "items" && event.index < bag_rows_.size()) {
            chosen_ = bag_rows_[event.index];
            static_cast<void>(ui_.open("item_actions"));
        }
    } else if (event.screen == "item_actions") {
        act(event.element);
    } else if (event.screen == "equipment") {
        status_.clear();
        const auto names = slots();
        if (event.element == "slots" && event.index < names.size()) {
            const auto done = character_.unequip(names[event.index]);
            status_ = done ? "Unequipped." : done.error().message;
        }
    } else if (event.screen == "storage") {
        status_.clear();
        if (event.element == "stored" && storage_ && event.index < storage_rows_.size()) {
            const auto id = storage_rows_[event.index];
            const auto* stack = storage_->contents().find(id);
            const auto done = stack
                ? storage_->take(character_.inventory(), id, stack->quantity)
                : rejected("The item is gone.");
            status_ = done ? "Taken." : done.error().message;
        }
    }
}

void InventoryUi::act(const std::string& action)
{
    if (action != "use" && action != "equip" && action != "drop" &&
        action != "drop_all" && action != "transfer") {
        status_.clear();
        return;
    }

    Inventory& bag = character_.inventory();
    const auto* stack = bag.find(chosen_);
    core::Result<void> done = rejected("The item is gone.");
    std::string success;
    if (stack != nullptr) {
        const ItemInstance item = *stack; // The operation may remove the stack.
        if (action == "use") {
            success = "Used.";
            if (user_ == nullptr) {
                done = rejected("Items cannot be used here.");
            } else {
                // Uses with a target are chosen in the game world, not here.
                const auto used = user_->use(character_, {item.definition_id, {}, 0});
                done = used ? core::Result<void>::success()
                            : core::Result<void>::failure(used.error());
            }
        } else if (action == "equip") {
            success = "Equipped.";
            done = equip_chosen();
        } else if (action == "transfer") {
            success = "Stored.";
            done = storage_ ? storage_->put(bag, chosen_, item.quantity)
                            : rejected("There is nowhere to put it.");
        } else {
            success = "Dropped.";
            const auto definition = core::find_item_definition(registry_, item.definition_id);
            if (!definition) {
                done = core::Result<void>::failure(definition.error());
            } else if (definition.value()->data().quest_item) {
                done = rejected("Quest items cannot be dropped.");
            } else {
                done = bag.remove(chosen_, action == "drop_all" ? item.quantity : 1);
            }
        }
    }
    status_ = done ? success : done.error().message;
    // Nothing is left to act on, so return to the list.
    if (bag.find(chosen_) == nullptr) ui_.back();
}

core::Result<void> InventoryUi::equip_chosen()
{
    Equipment& equipment = character_.equipment();
    const auto* stack = character_.inventory().find(chosen_);
    if (stack == nullptr) return rejected("The item is gone.");
    const auto definition = equipment.definition_for(stack->definition_id);
    if (!definition) return core::Result<void>::failure(definition.error());
    const auto& wanted = definition.value()->data().slots;

    // The first free slot that accepts it, otherwise swap with the first one.
    std::optional<core::Result<void>> failure;
    for (const auto& slot : wanted) {
        if (equipment.find(slot) != nullptr) continue;
        auto done = character_.equip(chosen_, slot);
        if (done) return done;
        failure = std::move(done);
    }
    if (failure) return *failure;
    if (wanted.empty()) return rejected("No slot accepts it.");
    return character_.swap(chosen_, wanted.front());
}

core::Result<void> InventoryUi::refresh()
{
    const std::string screen{ui_.screen()};
    // The status outlives moves between these screens, but not leaving them.
    if (screen != "inventory" && screen != "item_actions" && screen != "equipment" &&
        screen != "storage") {
        status_.clear();
    }
    core::Result<void> result = core::Result<void>::success();
    const auto keep = [&result](core::Result<void> done) {
        if (!done && result) result = std::move(done);
    };
    const auto text = [&](const char* id, std::string value) {
        keep(ui_.set_text(screen, id, std::move(value)));
    };
    const auto description = [&](const core::AssetId& id) {
        const auto found = registry_.find(id);
        return found ? found.value()->metadata().description : std::string{};
    };
    const auto details = [&](const ItemInstance* item) {
        std::string line;
        if (item != nullptr) {
            const auto found = core::find_item_definition(registry_, item->definition_id);
            line = "Qty " + std::to_string(item->quantity);
            if (found) {
                const std::uint64_t each = found.value()->data().weight;
                line += "  Weight " + std::to_string(each * item->quantity);
            }
            if (item->durability) line += "  Durability " + std::to_string(*item->durability);
        }
        text("detail", line);
        text("description", item ? description(item->definition_id) : std::string{});
    };
    // Fills a list with stacks and describes the selected one.
    const auto list = [&](const char* id, const Inventory& from,
                          std::vector<core::AssetId>& rows) {
        rows.clear();
        std::vector<std::string> labels;
        for (const auto& item : from.stacks()) {
            rows.push_back(item.instance_id);
            labels.push_back(name_of(item.definition_id) + " x" + std::to_string(item.quantity));
        }
        keep(ui_.set_items(screen, id, std::move(labels)));
        const auto row = ui_.selected(screen, id);
        details(row < rows.size() ? from.find(rows[row]) : nullptr);
    };
    const auto capacity = [&](const Inventory& from) {
        const auto& limits = from.limits();
        const auto weight = from.total_weight();
        text("weight", "Weight " + (weight ? limited(weight.value(), limits.max_weight) : "?"));
        std::optional<std::uint64_t> stacks;
        if (limits.max_stacks) stacks = *limits.max_stacks;
        text("capacity", "Stacks " + limited(from.stacks().size(), stacks) + "  Units " +
                             limited(from.total_quantity(), limits.max_quantity));
    };

    if (screen == "inventory") {
        list("items", character_.inventory(), bag_rows_);
        capacity(character_.inventory());
    } else if (screen == "item_actions") {
        const auto* item = character_.inventory().find(chosen_);
        text("title", item ? name_of(item->definition_id) : std::string{});
        details(item);
        capacity(character_.inventory());
    } else if (screen == "equipment") {
        const auto names = slots();
        std::vector<std::string> labels;
        for (const auto& slot : names) {
            const auto* item = character_.equipment().find(slot);
            labels.push_back(slot + ": " + (item ? name_of(item->definition_id) : "-"));
        }
        keep(ui_.set_items(screen, "slots", std::move(labels)));
        const auto row = ui_.selected(screen, "slots");
        details(row < names.size() ? character_.equipment().find(names[row]) : nullptr);
        const auto summary = character_.equipment().summary();
        text("weight", "Worn weight " +
                           (summary ? std::to_string(summary.value().weight) : std::string{"?"}));
    } else if (screen == "storage" && storage_ != nullptr) {
        list("stored", storage_->contents(), storage_rows_);
        capacity(storage_->contents());
    } else {
        return result;
    }
    text("status", status_);
    return result;
}

} // namespace retroforge::engine
