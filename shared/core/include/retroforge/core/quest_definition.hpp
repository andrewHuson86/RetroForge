#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

enum class QuestStatus : std::uint8_t { available, active, completed, failed, abandoned };

enum class QuestRequirementType : std::uint8_t {
    quest_status, // target: quest definition; status.
    item,         // target: item definition; minimum: units held.
    statistic,    // key; minimum and/or maximum.
    reputation,   // target; minimum, maximum and/or level.
    world         // key: a flag the game answers for.
};

struct QuestRequirement {
    QuestRequirementType type{QuestRequirementType::world};
    AssetId target{};
    std::string key;
    std::optional<std::int64_t> minimum;
    std::optional<std::int64_t> maximum;
    std::optional<std::string> level;
    QuestStatus status{QuestStatus::completed};

    friend bool operator==(const QuestRequirement&, const QuestRequirement&) = default;
};

// item_collection, quest_state and reputation are checked against current
// state. The others are counted from signals the game reports.
enum class QuestObjectiveType : std::uint8_t {
    item_collection,
    entity_defeat,
    interaction,
    dialogue,
    location,
    container,
    quest_state,
    reputation
};

struct QuestObjective {
    std::string id; // Unique within the whole quest.
    std::string description;
    QuestObjectiveType type{QuestObjectiveType::interaction};
    AssetId target{}; // Item, entity, quest or reputation target.
    std::string key;  // Game-defined name, such as a dialogue node.
    std::uint64_t count{1}; // Must be 1 for quest_state and reputation.
    std::optional<std::int64_t> minimum; // Reputation only.
    std::optional<std::int64_t> maximum; // Reputation only.
    std::optional<std::string> level;    // Reputation only.
    QuestStatus status{QuestStatus::completed}; // quest_state only.

    friend bool operator==(const QuestObjective&, const QuestObjective&) = default;
};

struct QuestBranch {
    std::string step; // A later step.
    std::vector<QuestRequirement> requirements;
    bool choice{}; // Taken only when the game chooses it.

    friend bool operator==(const QuestBranch&, const QuestBranch&) = default;
};

// All objectives are required. Without branches the next step in order follows.
struct QuestStep {
    std::string id;
    std::string description;
    bool sequential{true}; // Objectives progress one at a time, in order.
    std::vector<QuestObjective> objectives;
    std::vector<QuestBranch> branches;
    bool final{}; // Completing this step completes the quest.

    friend bool operator==(const QuestStep&, const QuestStep&) = default;
};

// type "item", "currency", "statistic" and "reputation" are built in; a game
// may register handlers for others.
struct QuestReward {
    std::string id;
    std::string type;
    AssetId target{};
    std::string key;
    std::int64_t amount{};

    friend bool operator==(const QuestReward&, const QuestReward&) = default;
};

struct QuestData {
    std::string name;        // For runtime-created quests; assets use metadata.
    std::string description; // Likewise.
    std::string category;
    bool repeatable{};
    std::vector<QuestRequirement> requirements;
    std::vector<QuestStep> steps; // The first is where the quest starts.
    std::vector<QuestReward> rewards;

    friend bool operator==(const QuestData&, const QuestData&) = default;
};

// Checks structure only; references to other assets are checked where used.
[[nodiscard]] Result<void> validate_quest_data(const QuestData& data);

[[nodiscard]] Result<std::string> serialize_quest_data(const QuestData& data);
// Reads the form above without validating it.
[[nodiscard]] Result<QuestData> parse_quest_data(std::string_view serialized);

class QuestDefinition final : public AssetDefinition {
public:
    QuestDefinition(AssetMetadata metadata, QuestData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const QuestData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    QuestData data_;
};

// Fails if the asset is missing or is not a quest definition.
[[nodiscard]] Result<std::shared_ptr<const QuestDefinition>> find_quest_definition(
    const AssetRegistry& registry, const AssetId& id);

class QuestDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// The common asset document with an added "quest" object.
class JsonQuestDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
