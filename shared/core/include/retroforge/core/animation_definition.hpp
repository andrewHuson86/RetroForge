#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// The dependency role naming a sprite used by one or more frames.
inline constexpr std::string_view animation_sprite_role = "sprite";

enum class PlaybackDirection : std::uint8_t {
    forward,
    reverse,
    ping_pong
};

// What a one-shot animation shows once it has finished. "First" and "last" are
// in playback order. Looping animations never finish.
enum class CompletionBehavior : std::uint8_t {
    hold_last_frame,
    return_to_first_frame,
    hide
};

struct AnimationFrame {
    AssetId sprite_id;
    std::uint32_t duration_ms{}; // Must be positive.
    std::vector<std::string> events; // Raised when the frame is entered.

    friend bool operator==(const AnimationFrame&, const AnimationFrame&) = default;
};

struct AnimationData {
    std::vector<AnimationFrame> frames;
    bool loop{true};
    PlaybackDirection direction{PlaybackDirection::forward};
    CompletionBehavior completion{CompletionBehavior::hold_last_frame};

    friend bool operator==(const AnimationData&, const AnimationData&) = default;
};

// Describes an animation. Each sprite it uses is listed once in the metadata
// dependencies with role animation_sprite_role; frames may repeat it.
class AnimationDefinition final : public AssetDefinition {
public:
    AnimationDefinition(AssetMetadata metadata, AnimationData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const AnimationData& data() const noexcept { return data_; }
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    AnimationData data_;
};

// Reports AnimationDefinition::validate() through the validation framework.
// Common metadata problems are left to AssetMetadataValidator.
class AnimationDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports animation sprite dependencies that name an asset of another kind.
// Assets that do not exist are left to AssetDependencyGraphValidator.
class AnimationReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "animation" object.
class JsonAnimationDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
