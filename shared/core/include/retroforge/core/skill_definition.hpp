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

enum class AbilityActivation : std::uint8_t { passive, activated };

struct AbilityData {
    AbilityActivation activation{AbilityActivation::passive};

    friend bool operator==(const AbilityData&, const AbilityData&) = default;
};

class AbilityDefinition final : public AssetDefinition {
public:
    AbilityDefinition(AssetMetadata metadata, AbilityData data)
        : AssetDefinition(std::move(metadata)), data_(data) {}

    [[nodiscard]] const AbilityData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    AbilityData data_;
};

// Another node of the same tree that must have at least this rank.
struct SkillPrerequisite {
    std::string node;
    std::uint32_t rank{1};

    friend bool operator==(const SkillPrerequisite&, const SkillPrerequisite&) = default;
};

struct SkillNode {
    std::string id;     // Unique within the tree; saved once learned.
    std::string branch; // One of the tree's branches.
    std::uint32_t max_rank{1};
    std::uint32_t cost{1};  // Skill points for each rank; may be zero.
    std::uint32_t level{1}; // Character level needed.
    std::vector<SkillPrerequisite> prerequisites; // All are needed.
    std::vector<std::string> conditions;          // Decided by the game.
    AssetId ability{}; // Learned with the first rank; null for none.
    std::vector<QuestRequirement> requirements;  // All are needed for each rank.
    std::map<AssetId, std::uint32_t> item_costs; // Taken for each rank.
    std::map<AssetId, std::uint64_t> currency_costs; // In base units, for each rank.

    friend bool operator==(const SkillNode&, const SkillNode&) = default;
};

struct SkillTreeData {
    std::vector<std::string> branches;
    std::vector<SkillNode> nodes;

    friend bool operator==(const SkillTreeData&, const SkillTreeData&) = default;
};

class SkillTreeDefinition final : public AssetDefinition {
public:
    SkillTreeDefinition(AssetMetadata metadata, SkillTreeData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const SkillTreeData& data() const noexcept { return data_; }
    // Null if there is no such node.
    [[nodiscard]] const SkillNode* node(std::string_view id) const noexcept;
    // Structure, prerequisite ranks and cycles; see check_skill_tree_references.
    [[nodiscard]] Result<void> validate() const;

private:
    SkillTreeData data_;
};

// Fail if the asset is missing or of another kind.
[[nodiscard]] Result<std::shared_ptr<const AbilityDefinition>> find_ability_definition(
    const AssetRegistry& registry, const AssetId& id);
[[nodiscard]] Result<std::shared_ptr<const SkillTreeDefinition>> find_skill_tree_definition(
    const AssetRegistry& registry, const AssetId& id);

// Checks node abilities, requirement and cost targets, and that some progression definition of the project
// reaches every level a node needs.
[[nodiscard]] Result<void> check_skill_tree_references(const SkillTreeData& data,
                                                       const AssetRegistry& registry);

// Checks ability and skill tree definitions.
class SkillDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports broken references of valid skill trees.
class SkillReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "ability" object.
class JsonAbilityDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

// The common asset document with an added "skill_tree" object.
class JsonSkillTreeDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
