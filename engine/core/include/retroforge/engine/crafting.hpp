#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/recipe_definition.hpp>
#include <retroforge/engine/currency.hpp>
#include <retroforge/engine/domain_notification.hpp>
#include <retroforge/engine/inventory.hpp>
#include <retroforge/engine/quest.hpp>
#include <retroforge/engine/skills.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace retroforge::engine {

struct CraftingRequest {
    core::AssetId recipe{};
    core::AssetId crafter{};
    // Searched in order for tools, inputs and item costs. No repeats.
    std::vector<Inventory*> sources;
    Inventory* output{};  // May also be a source.
    Wallet* wallet{};     // Needed only for currency costs.
};

enum class CraftingShortfallKind : std::uint8_t {
    input, tool, item_cost, currency_cost, ability, requirement, condition, output_capacity
};

struct CraftingShortfall {
    CraftingShortfallKind kind{};
    core::AssetId id{}; // Item, currency, ability or requirement target.
    std::string name;   // Condition, requirement key or capacity error code.
    std::uint64_t required{}; // Units, amount or durability; else zero.
    std::uint64_t available{};
};

struct CraftingReport {
    std::vector<CraftingShortfall> missing;
    [[nodiscard]] bool craftable() const noexcept { return missing.empty(); }
};

// Handlers must not throw. Without one, what it answers is not met.
using CraftingConditionHandler =
    std::function<bool(const core::AssetId& crafter, const std::string& condition)>;
using CraftingRequirementHandler = std::function<bool(
    const core::AssetId& crafter, const std::vector<core::QuestRequirement>& requirements)>;
using CraftingAbilityHandler =
    std::function<bool(const core::AssetId& crafter, const core::AssetId& ability)>;

// Crafts recipes. It has no state to save: results live in inventories and
// wallets. The registry must outlive it. Not thread safe.
class CraftingService {
public:
    explicit CraftingService(const core::AssetRegistry& registry) : registry_(registry) {}
    CraftingService(const CraftingService&) = delete;
    CraftingService& operator=(const CraftingService&) = delete;

    // Receives item_crafted or crafting_failed after craft. It must outlive this.
    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }
    void set_condition_handler(CraftingConditionHandler handler) {
        condition_ = std::move(handler);
    }
    void set_requirement_handler(CraftingRequirementHandler handler) {
        requirement_ = std::move(handler);
    }
    void set_ability_handler(CraftingAbilityHandler handler) { ability_ = std::move(handler); }

    // What stops the craft now. Changes and publishes nothing. Output capacity
    // is checked only when nothing else is missing. Fails for an unusable
    // recipe or request.
    [[nodiscard]] core::Result<CraftingReport> query(const CraftingRequest& request) const;

    // Everything is taken and made, or nothing changes. Inventory listeners run
    // after all changes, then the sink.
    [[nodiscard]] core::Result<void> craft(const CraftingRequest& request);

private:
    struct Plan;
    [[nodiscard]] core::Result<Plan> plan(const CraftingRequest& request) const;

    const core::AssetRegistry& registry_;
    IDomainNotificationSink* sink_{};
    CraftingConditionHandler condition_;
    CraftingRequirementHandler requirement_;
    CraftingAbilityHandler ability_;
};

// Answer requirements and abilities from these, which must outlive the service.
void set_quest_requirements(CraftingService& crafting, const QuestLog& log);
void set_skill_abilities(CraftingService& crafting, const SkillStore& skills);

// For the sink: refreshes the crafter's collection objectives and reports an
// "interaction" signal with the recipe as target and the key "crafted".
[[nodiscard]] core::Result<void> report_crafting(QuestLog& log, const ItemCrafted& crafted);

} // namespace retroforge::engine
