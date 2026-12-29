#include <retroforge/engine/crafting.hpp>

#include "event_internal.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <optional>
#include <set>

namespace retroforge::engine {

using core::AssetId;
using core::ToolMode;
using detail::event_error;
using detail::event_reject;
using Kind = CraftingShortfallKind;

// The state after a craft, ready to commit.
struct CraftingService::Plan {
    CraftingReport report;
    std::vector<Inventory*> inventories;
    std::vector<std::vector<ItemInstance>> stacks; // Parallel to inventories.
    std::map<AssetId, std::uint64_t> balances;
};

core::Result<CraftingService::Plan> CraftingService::plan(const CraftingRequest& request) const {
    using Planned = core::Result<Plan>;
    const auto found = core::find_recipe_definition(registry_, request.recipe);
    if (!found) return Planned::failure(found.error());
    if (const auto valid = found.value()->validate(); !valid) {
        return Planned::failure(valid.error());
    }
    const core::RecipeData& data = found.value()->data();
    if (const auto known = core::check_recipe_references(data, registry_); !known) {
        return Planned::failure(known.error());
    }
    std::set<const Inventory*> seen;
    for (const auto* source : request.sources) {
        if (!source || !seen.insert(source).second) {
            return Planned::failure(
                event_error("crafting.request", "A source is null or repeated."));
        }
    }
    if (request.crafter.is_null() || !request.output) {
        return Planned::failure(
            event_error("crafting.request", "A crafter and an output are needed."));
    }

    Plan plan;
    auto& missing = plan.report.missing;

    // Handlers first, as they may change what is read below.
    for (const auto& name : data.conditions) {
        const auto handler = condition_; // It may replace itself.
        if (!handler || !handler(request.crafter, name)) {
            missing.push_back({Kind::condition, {}, name});
        }
    }
    for (const auto& need : data.requirements) {
        const auto handler = requirement_;
        if (!handler || !handler(request.crafter, {need})) {
            missing.push_back({Kind::requirement, need.target, need.key});
        }
    }
    for (const auto& ability : data.abilities) {
        const auto handler = ability_;
        if (!handler || !handler(request.crafter, ability)) {
            missing.push_back({Kind::ability, ability});
        }
    }

    plan.inventories = request.sources;
    if (!seen.contains(request.output)) plan.inventories.push_back(request.output);
    for (const auto* inventory : plan.inventories) plan.stacks.push_back(inventory->stacks_);
    const auto sources = request.sources.size();

    // Removes units from the sources in order, newest stacks first, or
    // records the shortfall.
    const auto take = [&](const AssetId& item, std::uint32_t quantity, Kind kind) {
        std::uint64_t held = 0;
        for (std::size_t i = 0; i < sources; ++i) held += request.sources[i]->count(item);
        if (held < quantity) {
            missing.push_back({kind, item, {}, quantity, held});
            return;
        }
        for (std::size_t i = 0; i < sources; ++i) {
            auto& stacks = plan.stacks[i];
            for (auto n = stacks.size(); n-- > 0 && quantity != 0;) {
                if (stacks[n].definition_id != item) continue;
                const auto taken = std::min(quantity, stacks[n].quantity);
                stacks[n].quantity -= taken;
                quantity -= taken;
            }
            std::erase_if(stacks, [](const auto& stack) { return stack.quantity == 0; });
        }
    };

    for (const auto& tool : data.tools) {
        if (tool.mode == ToolMode::consumed) {
            take(tool.item, 1, Kind::tool);
            continue;
        }
        // The most worn stack that can bear the loss; any stack if retained.
        ItemInstance* chosen = nullptr;
        std::uint64_t best = 0;
        bool held = false;
        for (std::size_t i = 0; i < sources; ++i) {
            for (auto& stack : plan.stacks[i]) {
                if (stack.definition_id != tool.item) continue;
                held = true;
                const std::uint32_t durability = stack.durability.value_or(0);
                best = std::max<std::uint64_t>(best, durability);
                if (tool.mode == ToolMode::damaged && durability < tool.durability_loss) continue;
                if (!chosen || durability < chosen->durability.value_or(0)) chosen = &stack;
            }
        }
        if (!chosen) {
            missing.push_back({Kind::tool, tool.item, {},
                               tool.mode == ToolMode::damaged ? tool.durability_loss : 1u,
                               held ? best : 0});
        } else if (tool.mode == ToolMode::damaged) {
            // Durable items do not stack, so this is one unit.
            *chosen->durability -= tool.durability_loss;
        }
    }
    for (const auto& [item, quantity] : data.inputs) take(item, quantity, Kind::input);
    for (const auto& [item, quantity] : data.item_costs) take(item, quantity, Kind::item_cost);

    if (request.wallet) plan.balances = request.wallet->balances_;
    for (const auto& [currency, amount] : data.currency_costs) {
        const auto held = request.wallet ? request.wallet->balance(currency) : 0;
        if (held < amount) {
            missing.push_back({Kind::currency_cost, currency, {}, amount, held});
        } else if (held == amount) {
            plan.balances.erase(currency);
        } else {
            plan.balances[currency] = held - amount;
        }
    }
    if (!missing.empty()) return Planned::success(std::move(plan));

    const auto output = static_cast<std::size_t>(
        std::find(plan.inventories.begin(), plan.inventories.end(), request.output) -
        plan.inventories.begin());
    for (const auto& [item, quantity] : data.outputs) {
        const auto definition = core::find_item_definition(registry_, item);
        if (!definition) return Planned::failure(definition.error());
        ItemInstance units{{}, item, quantity, std::nullopt};
        if (definition.value()->data().max_durability != 0) {
            units.durability = definition.value()->data().max_durability;
        }
        const auto filled = request.output->fill(plan.stacks[output], units, false);
        if (!filled) {
            if (filled.error().code != "inventory.too_many_stacks") {
                return Planned::failure(filled.error());
            }
            missing.push_back({Kind::output_capacity, item, filled.error().code});
            return Planned::success(std::move(plan));
        }
    }
    for (std::size_t i = 0; i < plan.inventories.size(); ++i) {
        const auto* inventory = plan.inventories[i];
        if (const auto fits = inventory->check(plan.stacks[i], inventory->limits_); !fits) {
            missing.push_back({Kind::output_capacity, {}, fits.error().code});
            break;
        }
    }
    return Planned::success(std::move(plan));
}

core::Result<CraftingReport> CraftingService::query(const CraftingRequest& request) const {
    auto planned = plan(request);
    if (!planned) return core::Result<CraftingReport>::failure(planned.error());
    return core::Result<CraftingReport>::success(std::move(planned.value().report));
}

core::Result<void> CraftingService::craft(const CraftingRequest& request) {
    using Done = core::Result<void>;
    const auto failed = [&](const core::Error& error) {
        if (sink_) sink_->publish(CraftingFailed{request.crafter, request.recipe, error.code});
        return Done::failure(error);
    };
    auto planned = plan(request);
    if (!planned) return failed(planned.error());
    Plan& next = planned.value();
    if (!next.report.craftable()) {
        const auto full = next.report.missing.front().kind == Kind::output_capacity;
        return failed(event_error(full ? "crafting.capacity" : "crafting.missing",
                                  full ? "The results do not fit."
                                       : "Something the recipe needs is missing."));
    }

    // Commit everything before any listener runs.
    std::vector<InventoryEvent> events;
    events.reserve(next.inventories.size());
    for (std::size_t i = 0; i < next.inventories.size(); ++i) {
        Inventory& inventory = *next.inventories[i];
        InventoryLimits kept = inventory.limits_;
        events.push_back(inventory.commit(std::move(next.stacks[i]), std::move(kept)));
    }
    if (request.wallet) request.wallet->balances_.swap(next.balances);
    for (std::size_t i = 0; i < next.inventories.size(); ++i) {
        next.inventories[i]->notify(events[i]);
    }
    if (sink_) sink_->publish(ItemCrafted{request.crafter, request.recipe});
    return Done::success();
}

void set_quest_requirements(CraftingService& crafting, const QuestLog& log) {
    crafting.set_requirement_handler([&log](const auto& crafter, const auto& requirements) {
        return log.meets(crafter, requirements);
    });
}

void set_skill_abilities(CraftingService& crafting, const SkillStore& skills) {
    crafting.set_ability_handler([&skills](const auto& crafter, const auto& ability) {
        return skills.has_ability(crafter, ability);
    });
}

core::Result<void> report_crafting(QuestLog& log, const ItemCrafted& crafted) {
    log.refresh(crafted.crafter_id);
    return log.report(crafted.crafter_id, {core::QuestObjectiveType::interaction,
                                           crafted.recipe_id, "crafted", 1, {}});
}

} // namespace retroforge::engine
