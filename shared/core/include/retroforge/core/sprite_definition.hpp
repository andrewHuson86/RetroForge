#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/math.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// The dependency role naming the texture a sprite is cut from.
inline constexpr std::string_view sprite_texture_role = "texture";

struct SpriteData {
    RectI source{};       // All zero selects the whole image.
    Vec2i display_size{}; // Logical pixels. Zero uses the source size.
    Vec2i origin{};       // Display pixels from the top left, before flipping.
    Vec2i offset{};       // Logical pixels added when drawing.
    bool flip_horizontal{};
    bool flip_vertical{};

    friend bool operator==(const SpriteData&, const SpriteData&) = default;
};

// Describes a sprite. Holds no loaded texture: that is referenced by asset ID
// through the single metadata dependency with role sprite_texture_role.
class SpriteDefinition final : public AssetDefinition {
public:
    SpriteDefinition(AssetMetadata metadata, SpriteData data)
        : AssetDefinition(std::move(metadata)), data_(data) {}

    [[nodiscard]] const SpriteData& data() const noexcept { return data_; }
    [[nodiscard]] Result<AssetId> texture_id() const;
    // Checks everything that does not need the image itself.
    [[nodiscard]] Result<void> validate() const;

private:
    SpriteData data_;
};

// Reports SpriteDefinition::validate() through the validation framework.
// Common metadata problems are left to AssetMetadataValidator.
class SpriteDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// The common asset document with an added "sprite" object.
class JsonSpriteDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
