#pragma once
#include <retroforge/core/map_definition.hpp>
namespace retroforge::core {
struct MapPiecePoint { std::string name; Vec2i position{}; friend bool operator==(const MapPiecePoint&, const MapPiecePoint&) = default; };
struct MapPieceConnection { std::string name; std::string exit_point; std::string entry_point; friend bool operator==(const MapPieceConnection&, const MapPieceConnection&) = default; };
struct MapPieceTrigger { std::string name; Vec2i position{}; Vec2i size{1,1}; std::string action; friend bool operator==(const MapPieceTrigger&, const MapPieceTrigger&) = default; };
struct MapPieceData {
 MapData map;
 std::vector<MapPiecePoint> entry_points, exit_points;
 std::vector<MapPieceConnection> connections;
 std::map<std::string,std::string> environment;
 std::vector<MapPieceTrigger> triggers;
 friend bool operator==(const MapPieceData&, const MapPieceData&) = default;
};
class MapPieceDefinition final : public AssetDefinition {
public:
 MapPieceDefinition(AssetMetadata metadata, MapPieceData data) : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}
 [[nodiscard]] const MapPieceData& data() const noexcept { return data_; }
 [[nodiscard]] Result<void> validate() const;
private: MapPieceData data_;
};
class MapPieceDefinitionValidator final : public IObjectValidator {
public: [[nodiscard]] ValidationResult validate(const AssetDefinition&) const override;
};
class JsonMapPieceDefinitionCodec final : public IAssetDefinitionCodec {
public:
 [[nodiscard]] AssetKind supported_kind() const noexcept override;
 [[nodiscard]] Result<std::string> serialize(const AssetDefinition&) const override;
 [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(std::string_view) const override;
};
} // namespace retroforge::core
