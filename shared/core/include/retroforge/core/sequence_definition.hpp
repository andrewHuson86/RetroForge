#pragma once

// Data of title screens, cutscenes, intros, endings and credits.
// engine::SequencePlayer plays it.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/math.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

inline constexpr std::size_t max_sequence_scenes = 256;
inline constexpr std::size_t max_sequence_elements = 64; // Per scene.

enum class SequenceElementType : std::uint8_t { background, sprite, animation, text };

struct SequenceElement {
    SequenceElementType type{SequenceElementType::sprite};
    // A texture or sprite; an animation for animation. Unused by text.
    std::optional<AssetId> asset;
    std::string text;                      // Text only.
    std::uint32_t characters_per_second{}; // Text only. Zero shows it at once.
    Vec2i position;                        // Canvas pixels.
    std::uint32_t start_ms{};              // Hidden until this time in the scene.
    // Moves from position to move_to over move_ms, from start_ms.
    std::optional<Vec2i> move_to;
    std::uint32_t move_ms{};
    friend bool operator==(const SequenceElement&, const SequenceElement&) = default;
};

struct SequenceCamera {
    Vec2i center;                  // World pixels.
    std::uint32_t transition_ms{}; // Zero moves at once.
    friend bool operator==(const SequenceCamera&, const SequenceCamera&) = default;
};

struct SequenceScene {
    std::string id;
    // Zero waits for advance, or for the dialogue to end if there is one.
    std::uint32_t duration_ms{};
    std::uint32_t transition_ms{}; // Fade-in.
    std::vector<SequenceElement> elements; // Back to front.
    std::optional<AssetId> event;          // Started when the scene is entered.
    std::optional<AssetId> audio;          // For the game to play.
    std::string dialogue;                  // A dialogue key; empty for none.
    std::optional<SequenceCamera> camera;
    friend bool operator==(const SequenceScene&, const SequenceScene&) = default;
};

struct SequenceData {
    // Named by sequence.start and sequence_completed. Unique in a project.
    std::string key;
    bool skippable{};
    bool block_input{true};
    std::optional<AssetId> skip_event; // Started when skipped.
    std::vector<SequenceScene> scenes; // Played in order.
    friend bool operator==(const SequenceData&, const SequenceData&) = default;
};

class SequenceDefinition final : public AssetDefinition {
public:
    SequenceDefinition(AssetMetadata metadata, SequenceData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const SequenceData& data() const noexcept { return data_; }
    // Structure only.
    [[nodiscard]] Result<void> validate() const;

private:
    SequenceData data_;
};

// Expects valid data. Checks assets, events and dialogue keys.
[[nodiscard]] Result<void> check_sequence_references(const SequenceData& data,
                                                     const AssetRegistry& registry);

[[nodiscard]] Result<std::shared_ptr<const SequenceDefinition>> find_sequence_definition(
    const AssetRegistry& registry, std::string_view key);

class SequenceDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Broken references and repeated keys.
class SequenceReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

class JsonSequenceDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
