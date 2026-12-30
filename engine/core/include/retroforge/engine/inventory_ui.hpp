#pragma once

#include <retroforge/engine/character.hpp>
#include <retroforge/engine/container.hpp>
#include <retroforge/engine/item_use.hpp>
#include <retroforge/engine/ui.hpp>

#include <string>
#include <vector>

namespace retroforge::engine {

// Drives the inventory screens of a Ui: "inventory", "item_actions",
// "equipment" and "storage" (see docs/DATA_FORMATS.md). It holds no inventory
// state: rows are refilled from the character and container, and only the ID of
// the chosen item is remembered. Everything passed in must outlive it.
class InventoryUi {
public:
    // Without a user, items cannot be used; without a container, not transferred.
    InventoryUi(Ui& ui, const core::AssetRegistry& registry, Character& character,
                ItemUser* user = nullptr, Container* storage = nullptr)
        : ui_(ui), registry_(registry), character_(character), user_(user), storage_(storage) {}

    // Acts on an event returned by Ui::handle. Ignores other screens' events.
    // A rejected operation changes nothing and is shown in the status text.
    void handle(const UiEvent& event);
    // Refills the current screen. Call after Ui::handle and after opening a
    // screen or changing items elsewhere. Fails if a screen lacks an element.
    [[nodiscard]] core::Result<void> refresh();

    [[nodiscard]] const std::string& status() const noexcept { return status_; }

private:
    void act(const std::string& action);
    [[nodiscard]] core::Result<void> equip_chosen();
    [[nodiscard]] std::vector<std::string> slots() const;
    [[nodiscard]] std::string name_of(const core::AssetId& definition_id) const;

    Ui& ui_;
    const core::AssetRegistry& registry_;
    Character& character_;
    ItemUser* user_;
    Container* storage_;
    core::AssetId chosen_{}; // Stack the action screen is about.
    std::vector<core::AssetId> bag_rows_;
    std::vector<core::AssetId> storage_rows_;
    std::string status_;
};

} // namespace retroforge::engine
