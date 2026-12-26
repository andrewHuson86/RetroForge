#include <retroforge/core/map_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/map_piece_definition.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

// JSON names, in TileLayer order.
constexpr std::array<std::string_view, 4> depth_names{
    "background", "ground", "decoration", "foreground"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_map", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

template <typename Number>
bool read_number(const Json& value, Number& output) {
    if (!value.is_number_integer()) return false;
    // Large unsigned values wrap negative here and are rejected below.
    const auto number = value.get<std::int64_t>();
    if (value.is_number_unsigned() && number < 0) return false;
    if (number < static_cast<std::int64_t>(std::numeric_limits<Number>::min()) ||
        number > static_cast<std::int64_t>(std::numeric_limits<Number>::max())) {
        return false;
    }
    output = static_cast<Number>(number);
    return true;
}

// Each of these throws nlohmann::json::exception for a missing key or wrong type.
Vec2i read_vector(const Json& value) {
    Vec2i result;
    if (!read_number(value.at("x"), result.x) || !read_number(value.at("y"), result.y)) {
        throw Json::other_error::create(501, "number out of range", &value);
    }
    return result;
}

bool read_data(const Json& map, MapData& data) {
    data.size = read_vector(map.at("size"));
    data.tile_size = read_vector(map.at("tile_size"));

    const Json& layers = map.at("layers");
    const Json& objects = map.at("objects");
    const Json& properties = map.at("properties");
    if (!layers.is_array() || !objects.is_array() || !properties.is_object()) return false;

    for (const Json& entry : layers) {
        MapLayer layer;
        layer.name = entry.at("name").get<std::string>();
        const auto depth = std::find(depth_names.begin(), depth_names.end(),
                                     entry.at("depth").get<std::string>());
        if (depth == depth_names.end()) return false;
        layer.depth = static_cast<TileLayer>(depth - depth_names.begin());
        layer.visible = entry.at("visible").get<bool>();
        layer.collision = entry.at("collision").get<bool>();
        const Json& cells = entry.at("cells");
        if (!cells.is_array()) return false;
        for (const Json& cell : cells) {
            std::uint32_t value{};
            if (!read_number(cell, value)) return false;
            layer.cells.push_back(value);
        }
        data.layers.push_back(std::move(layer));
    }
    for (const Json& entry : objects) {
        const auto id = AssetId::parse(entry.at("asset_id").get<std::string>());
        if (!id) return false;
        data.objects.push_back(
            {entry.at("name").get<std::string>(), id.value(), read_vector(entry.at("position"))});
    }
    for (const auto& [key, value] : properties.items()) {
        data.properties.emplace(key, value.get<std::string>());
    }
    return true;
}

} // namespace

std::vector<AssetId> MapDefinition::tile_ids() const {
    std::vector<AssetId> result;
    for (const auto& dependency : metadata().dependencies) {
        if (dependency.role == map_tile_role) result.push_back(dependency.asset_id);
    }
    return result;
}

Result<void> MapDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::map) {
        return reject("invalid_asset_kind", "A map definition must have the map kind.");
    }
    const Vec2i size = data_.size;
    if (size.x <= 0 || size.y <= 0 || std::int64_t{size.x} * size.y > max_map_cells) {
        return reject("invalid_map_size", "Map size must be positive and within the cell limit.");
    }
    const Vec2i tile = data_.tile_size;
    if (tile.x <= 0 || tile.y <= 0 || tile.x > max_map_tile_size || tile.y > max_map_tile_size) {
        return reject("invalid_map_tile_size", "Map tile size is out of range.");
    }
    if (data_.layers.size() > max_map_layers) {
        return reject("invalid_map_layer", "A map has too many layers.");
    }

    const auto tiles = tile_ids().size();
    const auto cells = static_cast<std::size_t>(std::int64_t{size.x} * size.y);
    std::set<std::string_view> layer_names;
    for (const auto& layer : data_.layers) {
        if (blank(layer.name) || !layer_names.insert(layer.name).second ||
            layer.depth > TileLayer::foreground) {
            return reject("invalid_map_layer", "Layers need unique names and a known depth.");
        }
        if (layer.cells.size() != cells) {
            return reject("invalid_map_cells", "A layer needs one cell per map position.");
        }
        if (std::any_of(layer.cells.begin(), layer.cells.end(),
                        [tiles](std::uint32_t cell) { return cell > tiles; })) {
            return reject("invalid_map_cells", "A cell names a tile the map does not depend on.");
        }
    }

    std::set<std::string_view> object_names;
    for (const auto& object : data_.objects) {
        const bool listed = std::any_of(
            metadata().dependencies.begin(), metadata().dependencies.end(),
            [&object](const auto& dependency) {
                return dependency.role == map_object_role &&
                       dependency.asset_id == object.asset_id;
            });
        const std::int64_t width = std::int64_t{size.x} * tile.x;
        const std::int64_t height = std::int64_t{size.y} * tile.y;
        if (blank(object.name) || !object_names.insert(object.name).second || !listed ||
            object.position.x < 0 || object.position.y < 0 || object.position.x >= width ||
            object.position.y >= height) {
            return reject("invalid_map_object",
                          "Objects need a unique name, an object dependency and a position "
                          "inside the map.");
        }
    }
    return Result<void>::success();
}

ValidationResult MapDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* map = dynamic_cast<const MapDefinition*>(&asset);
    if (map == nullptr || !map->metadata().validate()) return result;
    if (const auto valid = map->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.map." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = map->id();
        message.object_type = "MapDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult MapReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        const auto* map = dynamic_cast<const MapDefinition*>(asset.get());
        const auto* piece = dynamic_cast<const MapPieceDefinition*>(asset.get());
        if (map == nullptr && piece == nullptr) continue;
        const Vec2i tile_size = map ? map->data().tile_size : piece->data().map.tile_size;
        for (const auto& dependency : asset->metadata().dependencies) {
            if (dependency.role != map_tile_role) continue;
            const auto& id = dependency.asset_id;
            const auto target = registry.find(id);
            if (!target) continue;
            const auto* tile = dynamic_cast<const TileDefinition*>(target.value().get());
            if (tile != nullptr && tile->data().size == tile_size) continue;
            ValidationMessage message;
            message.code = tile == nullptr ? "project.map.not_a_tile"
                                           : "project.map.tile_size_mismatch";
            message.message = "Map tile asset " + id.to_string() +
                              " is not a tile of the map's tile size.";
            message.asset_id = asset->id();
            message.object_type = "AssetDependency";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonMapDefinitionCodec::supported_kind() const noexcept { return AssetKind::map; }

Result<std::string> JsonMapDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* map = dynamic_cast<const MapDefinition*>(&definition);
    if (map == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a map definition."));
    }
    if (const auto valid = map->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::map}.serialize(definition);
    if (!envelope) return envelope;

    const MapData& data = map->data();
    Json layers = Json::array();
    for (const auto& layer : data.layers) {
        layers.push_back({{"name", layer.name},
                          {"depth", depth_names[static_cast<std::size_t>(layer.depth)]},
                          {"visible", layer.visible},
                          {"collision", layer.collision},
                          {"cells", layer.cells}});
    }
    Json objects = Json::array();
    for (const auto& object : data.objects) {
        objects.push_back({{"name", object.name},
                           {"asset_id", object.asset_id.to_string()},
                           {"position", {{"x", object.position.x}, {"y", object.position.y}}}});
    }
    Json properties = Json::object();
    for (const auto& [key, value] : data.properties) properties[key] = value;

    Json document = Json::parse(envelope.value());
    document["asset"]["map"] = {
        {"size", {{"x", data.size.x}, {"y", data.size.y}}},
        {"tile_size", {{"x", data.tile_size.x}, {"y", data.tile_size.y}}},
        {"layers", std::move(layers)},
        {"objects", std::move(objects)},
        {"properties", std::move(properties)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Map text is not valid UTF-8."));
    }
}

Result<Definition> JsonMapDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::map}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    MapData data;
    try {
        if (!read_data(document.at("asset").at("map"), data)) {
            return Result<Definition>::failure(unreadable("A map field is invalid."));
        }
    } catch (const nlohmann::json::exception&) {
        return Result<Definition>::failure(unreadable("A map field is missing or invalid."));
    }
    auto map = std::make_shared<MapDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = map->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(map));
}

} // namespace retroforge::core
