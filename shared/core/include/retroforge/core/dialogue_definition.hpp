#pragma once

// Dialogue data only. engine::DialogueRunner plays it.

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/event_definition.hpp>

namespace retroforge::core {

inline constexpr std::size_t max_dialogue_nodes = 512;
inline constexpr std::size_t max_dialogue_entries = 16; // Choices or branches of a node.

struct DialogueSpeaker {
    std::string name;
    std::optional<AssetId> portrait; // A texture or sprite.
    friend bool operator==(const DialogueSpeaker&, const DialogueSpeaker&) = default;
};

struct DialogueChoice {
    std::string id; // Unique within the node.
    std::string text;
    std::optional<Condition> condition; // Hidden while false.
    std::string next;                   // A node ID; empty ends the dialogue.
    std::optional<AssetId> event;       // Started when chosen.
    friend bool operator==(const DialogueChoice&, const DialogueChoice&) = default;
};

struct DialogueBranch {
    Condition condition;
    std::string next; // Empty ends the dialogue.
    friend bool operator==(const DialogueBranch&, const DialogueBranch&) = default;
};

struct DialogueNode {
    std::string id;
    std::string speaker; // A key of speakers; empty for narration.
    std::string text;
    std::optional<AssetId> portrait; // Replaces the speaker's.
    std::optional<AssetId> event;    // Started when the node is entered.
    std::vector<DialogueChoice> choices;
    // Without a visible choice: the first true branch, otherwise next.
    std::vector<DialogueBranch> branches;
    std::string next;
    friend bool operator==(const DialogueNode&, const DialogueNode&) = default;
};

struct DialogueData {
    // Named by dialogue.start and dialogue_completed. Unique in a project.
    std::string key;
    std::uint32_t characters_per_second{}; // Zero shows text at once.
    std::map<std::string, DialogueSpeaker> speakers;
    std::string start;
    std::vector<DialogueNode> nodes;

    [[nodiscard]] const DialogueNode* node(std::string_view id) const noexcept;
    friend bool operator==(const DialogueData&, const DialogueData&) = default;
};

class DialogueDefinition final : public AssetDefinition {
public:
    DialogueDefinition(AssetMetadata metadata, DialogueData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const DialogueData& data() const noexcept { return data_; }
    // Structure and types only.
    [[nodiscard]] Result<void> validate() const;

private:
    DialogueData data_;
};

// Expects valid data. Checks portraits, events and literal condition targets.
[[nodiscard]] Result<void> check_dialogue_references(const DialogueData& data,
                                                     const AssetRegistry& registry);

[[nodiscard]] Result<std::shared_ptr<const DialogueDefinition>> find_dialogue_definition(
    const AssetRegistry& registry, std::string_view key);

class DialogueDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Broken references and repeated keys.
class DialogueReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

class JsonDialogueDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
