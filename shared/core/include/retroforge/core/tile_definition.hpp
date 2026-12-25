#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/math.hpp>
#include <retroforge/core/movement_capability.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// The dependency role naming the sprite a tile draws.
inline constexpr std::string_view tile_sprite_role = "sprite";

enum class TileLayer : std::uint8_t { background, ground, decoration, foreground };
enum class TileCollisionShape : std::uint8_t { none, solid, trigger };
enum class TileMovementArea : std::uint8_t { none, swimming, climbing };

struct TileVisual {
    bool visible{true};
    Color tint{255, 255, 255, 255};

    friend bool operator==(const TileVisual&, const TileVisual&) = default;
};

struct TileCollision {
    TileCollisionShape shape{TileCollisionShape::none};
    RectI bounds{}; // From the tile's top left. All zero is the whole tile.
    std::uint32_t layer{1};
    std::uint32_t mask{0xFFFFFFFFU};

    friend bool operator==(const TileCollision&, const TileCollision&) = default;
};

// Applies to a mover standing on the tile.
struct TileMovement {
    float speed_scale{1.0F};
    std::uint32_t blocked_capabilities{}; // movement_capability bits.
    TileMovementArea area{TileMovementArea::none}; // Needs a trigger shape.

    friend bool operator==(const TileMovement&, const TileMovement&) = default;
};

struct TileInteraction {
    std::string action;
    float range{}; // Logical pixels.

    friend bool operator==(const TileInteraction&, const TileInteraction&) = default;
};

struct TileData {
    Vec2i size{16, 16}; // Logical pixels.
    TileVisual visual{};
    TileCollision collision{};
    std::string terrain; // Empty for none.
    TileMovement movement{};
    TileLayer layer{TileLayer::ground};
    std::optional<TileInteraction> interaction;

    friend bool operator==(const TileData&, const TileData&) = default;
};

// Describes a tile; its tile ID is the asset ID. A visible tile has exactly one
// dependency with role tile_sprite_role, a hidden one at most one.
class TileDefinition final : public AssetDefinition {
public:
    TileDefinition(AssetMetadata metadata, TileData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const TileData& data() const noexcept { return data_; }
    [[nodiscard]] std::optional<AssetId> sprite_id() const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    TileData data_;
};

// Reports TileDefinition::validate() through the validation framework.
// Common metadata problems are left to AssetMetadataValidator.
class TileDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports tile sprite dependencies that name an asset of another kind.
// Assets that do not exist are left to AssetDependencyGraphValidator.
class TileReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "tile" object.
class JsonTileDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
