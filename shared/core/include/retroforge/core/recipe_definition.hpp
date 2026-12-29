#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/quest_definition.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

inline constexpr std::uint32_t max_recipe_quantity = 1'000'000;

// retained: must be held. consumed: one unit is used up. damaged: loses
// durability, and stays in the inventory even at zero.
enum class ToolMode : std::uint8_t { retained, consumed, damaged };

struct RecipeTool {
    AssetId item{};
    ToolMode mode{ToolMode::retained};
    std::uint32_t durability_loss{}; // Positive for damaged, otherwise zero.

    friend bool operator==(const RecipeTool&, const RecipeTool&) = default;
};

// An item is at most one of an input, a tool or an item cost.
struct RecipeData {
    std::string description;
    std::map<AssetId, std::uint32_t> inputs;  // At least two units in all.
    std::map<AssetId, std::uint32_t> outputs; // At least one item.
    std::vector<RecipeTool> tools;
    std::map<AssetId, std::uint32_t> item_costs;
    std::map<AssetId, std::uint64_t> currency_costs; // In base units.
    std::vector<AssetId> abilities;                  // All must be learned.
    std::vector<QuestRequirement> requirements;      // All must be met.
    std::vector<std::string> conditions;             // Decided by the game.

    friend bool operator==(const RecipeData&, const RecipeData&) = default;
};

class RecipeDefinition final : public AssetDefinition {
public:
    RecipeDefinition(AssetMetadata metadata, RecipeData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const RecipeData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    RecipeData data_;
};

// Fails if the asset is missing or of another kind.
[[nodiscard]] Result<std::shared_ptr<const RecipeDefinition>> find_recipe_definition(
    const AssetRegistry& registry, const AssetId& id);

// Checks that items, currencies, abilities and requirement targets exist, and
// that damaged tools have durability.
[[nodiscard]] Result<void> check_recipe_references(const RecipeData& data,
                                                   const AssetRegistry& registry);

class RecipeDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports broken references of valid recipes.
class RecipeReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "recipe" object.
class JsonRecipeDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
