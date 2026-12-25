#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/math.hpp>
#include <retroforge/core/tile_definition.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// Dependency roles naming the tiles a map places and the assets its objects use.
inline constexpr std::string_view map_tile_role = "tile";
inline constexpr std::string_view map_object_role = "object";

inline constexpr std::int64_t max_map_cells = 1 << 20; // Per layer.
inline constexpr std::int32_t max_map_tile_size = 1024;
inline constexpr std::size_t max_map_layers = 32;

struct MapLayer {
    std::string name; // Unique within the map.
    TileLayer depth{TileLayer::ground}; // Draw band; list order within a band.
    bool visible{true};
    bool collision{}; // Its tiles collide and affect movement.
    // Row by row. 0 is empty; n is the nth "tile" dependency.
    std::vector<std::uint32_t> cells;

    friend bool operator==(const MapLayer&, const MapLayer&) = default;
};

struct MapObject {
    std::string name; // Unique within the map.
    AssetId asset_id{}; // Also an "object" dependency.
    Vec2i position{}; // Logical pixels from the map's top left.

    friend bool operator==(const MapObject&, const MapObject&) = default;
};

struct MapData {
    Vec2i size{}; // In cells.
    Vec2i tile_size{16, 16}; // Logical pixels.
    std::vector<MapLayer> layers;
    std::vector<MapObject> objects;
    std::map<std::string, std::string> properties;

    friend bool operator==(const MapData&, const MapData&) = default;
};

class MapDefinition final : public AssetDefinition {
public:
    MapDefinition(AssetMetadata metadata, MapData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const MapData& data() const noexcept { return data_; }
    // The "tile" dependencies in order, as indexed by the cells.
    [[nodiscard]] std::vector<AssetId> tile_ids() const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    MapData data_;
};

// Reports MapDefinition::validate() through the validation framework.
class MapDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports "tile" dependencies that are not tiles of the map's tile size.
// Assets that do not exist are left to AssetDependencyGraphValidator.
class MapReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "map" object.
class JsonMapDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
