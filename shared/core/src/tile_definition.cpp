#include <retroforge/core/tile_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

// JSON names, in enum order.
constexpr std::array<std::string_view, 4> layer_names{
    "background", "ground", "decoration", "foreground"};
constexpr std::array<std::string_view, 3> shape_names{"none", "solid", "trigger"};
constexpr std::array<std::string_view, 3> area_names{"none", "swimming", "climbing"};
// In bit order.
constexpr std::array<std::string_view, 5> capability_names{
    "walk", "jump", "swim", "climb", "run"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_tile", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool non_negative(float value) {
    return std::isfinite(value) && value >= 0.0F;
}

// An integer in [minimum, maximum].
template <typename Number>
bool read_integer(const Json& object, const char* key, Number& output,
                  std::int64_t minimum = std::numeric_limits<Number>::min(),
                  std::int64_t maximum = std::numeric_limits<Number>::max()) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) return false;
    // Large unsigned values wrap negative here and are rejected below.
    const auto number = it->get<std::int64_t>();
    if (number < minimum || number > maximum || (it->is_number_unsigned() && number < 0)) {
        return false;
    }
    output = static_cast<Number>(number);
    return true;
}

bool read_float(const Json& object, const char* key, float& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return false;
    const auto number = it->get<double>();
    if (std::abs(number) > std::numeric_limits<float>::max()) return false;
    output = static_cast<float>(number);
    return true;
}

bool read_string(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

template <typename Enum, std::size_t Count>
bool read_name(const Json& object, const char* key,
               const std::array<std::string_view, Count>& names, Enum& output) {
    std::string text;
    if (!read_string(object, key, text)) return false;
    const auto found = std::find(names.begin(), names.end(), text);
    if (found == names.end()) return false;
    output = static_cast<Enum>(found - names.begin());
    return true;
}

bool read_capabilities(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_array()) return false;
    output = 0;
    for (const auto& entry : *it) {
        if (!entry.is_string()) return false;
        const auto found = std::find(capability_names.begin(), capability_names.end(),
                                     entry.get<std::string>());
        if (found == capability_names.end()) return false;
        output |= 1U << (found - capability_names.begin());
    }
    return true;
}

const Json* find_object(const Json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_object() ? &*it : nullptr;
}

bool read_data(const Json& tile, TileData& data) {
    const Json* size = find_object(tile, "size");
    const Json* visual = find_object(tile, "visual");
    const Json* collision = find_object(tile, "collision");
    const Json* movement = find_object(tile, "movement");
    if (!size || !visual || !collision || !movement) return false;
    const Json* tint = find_object(*visual, "tint");
    const Json* bounds = find_object(*collision, "bounds");
    const auto visible = visual->find("visible");
    if (!tint || !bounds || visible == visual->end() || !visible->is_boolean()) return false;
    data.visual.visible = visible->get<bool>();

    if (tile.contains("interaction")) {
        const Json* interaction = find_object(tile, "interaction");
        TileInteraction value;
        if (!interaction || !read_string(*interaction, "action", value.action) ||
            !read_float(*interaction, "range", value.range)) {
            return false;
        }
        data.interaction = std::move(value);
    }

    return read_integer(*size, "x", data.size.x) && read_integer(*size, "y", data.size.y) &&
           read_integer(*tint, "red", data.visual.tint.red) &&
           read_integer(*tint, "green", data.visual.tint.green) &&
           read_integer(*tint, "blue", data.visual.tint.blue) &&
           read_integer(*tint, "alpha", data.visual.tint.alpha) &&
           read_name(*collision, "shape", shape_names, data.collision.shape) &&
           read_integer(*bounds, "x", data.collision.bounds.x) &&
           read_integer(*bounds, "y", data.collision.bounds.y) &&
           read_integer(*bounds, "width", data.collision.bounds.width) &&
           read_integer(*bounds, "height", data.collision.bounds.height) &&
           read_integer(*collision, "layer", data.collision.layer) &&
           read_integer(*collision, "mask", data.collision.mask) &&
           read_string(tile, "terrain", data.terrain) &&
           read_float(*movement, "speed_scale", data.movement.speed_scale) &&
           read_capabilities(*movement, "blocked_capabilities",
                             data.movement.blocked_capabilities) &&
           read_name(*movement, "area", area_names, data.movement.area) &&
           read_name(tile, "layer", layer_names, data.layer);
}

} // namespace

std::optional<AssetId> TileDefinition::sprite_id() const {
    for (const auto& dependency : metadata().dependencies) {
        if (dependency.role == tile_sprite_role) return dependency.asset_id;
    }
    return std::nullopt;
}

Result<void> TileDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::tile) {
        return reject("invalid_asset_kind", "A tile definition must have the tile kind.");
    }
    const auto sprites = std::count_if(
        metadata().dependencies.begin(), metadata().dependencies.end(),
        [](const auto& dependency) { return dependency.role == tile_sprite_role; });
    if (sprites > 1 || (data_.visual.visible && sprites == 0)) {
        return reject("invalid_tile_sprite",
                      "A visible tile needs one sprite dependency; a hidden one at most one.");
    }
    if (data_.size.x <= 0 || data_.size.y <= 0) {
        return reject("invalid_tile_size", "Tile size must be positive.");
    }

    const TileCollision& collision = data_.collision;
    const RectI& bounds = collision.bounds;
    if (collision.shape > TileCollisionShape::trigger ||
        data_.movement.area > TileMovementArea::climbing || data_.layer > TileLayer::foreground) {
        return reject("invalid_tile_enum", "A tile has an unknown enumeration value.");
    }
    if (bounds != RectI{}) {
        if (collision.shape == TileCollisionShape::none) {
            return reject("invalid_tile_collision", "Bounds need a collision shape.");
        }
        // Subtraction cannot overflow once position and size are known positive.
        if (bounds.x < 0 || bounds.y < 0 || bounds.width <= 0 || bounds.height <= 0 ||
            bounds.width > data_.size.x - bounds.x || bounds.height > data_.size.y - bounds.y) {
            return reject("invalid_tile_collision",
                          "Collision bounds must have a positive size and lie inside the tile.");
        }
    }
    if (collision.shape != TileCollisionShape::none &&
        (collision.layer == 0 || collision.mask == 0)) {
        return reject("invalid_tile_collision",
                      "A collider with layer 0 or mask 0 interacts with nothing.");
    }

    if (!data_.terrain.empty() && blank(data_.terrain)) {
        return reject("invalid_tile_terrain", "Terrain must be empty or not blank.");
    }
    const TileMovement& movement = data_.movement;
    if (!non_negative(movement.speed_scale) ||
        (movement.blocked_capabilities & ~movement_capability::all) != 0) {
        return reject("invalid_tile_movement",
                      "Speed scale must be finite and non-negative, with known capabilities.");
    }
    if (movement.area != TileMovementArea::none &&
        collision.shape != TileCollisionShape::trigger) {
        return reject("invalid_tile_area", "A swim or climb area needs a trigger shape.");
    }
    if (data_.interaction &&
        (blank(data_.interaction->action) || !non_negative(data_.interaction->range))) {
        return reject("invalid_tile_interaction",
                      "An interaction needs an action and a finite, non-negative range.");
    }
    return Result<void>::success();
}

ValidationResult TileDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* tile = dynamic_cast<const TileDefinition*>(&asset);
    if (tile == nullptr || !tile->metadata().validate()) return result;
    if (const auto valid = tile->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.tile." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = tile->id();
        message.object_type = "TileDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult TileReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        if (asset->kind() != AssetKind::tile) continue;
        for (const auto& dependency : asset->metadata().dependencies) {
            if (dependency.role != tile_sprite_role) continue;
            const auto target = registry.find(dependency.asset_id);
            if (!target || target.value()->kind() == AssetKind::sprite) continue;
            ValidationMessage message;
            message.code = "project.tile.not_a_sprite";
            message.message =
                "Tile sprite asset " + dependency.asset_id.to_string() + " is not a sprite.";
            message.asset_id = asset->id();
            message.object_type = "AssetDependency";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonTileDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::tile;
}

Result<std::string> JsonTileDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* tile = dynamic_cast<const TileDefinition*>(&definition);
    if (tile == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a tile definition."));
    }
    if (const auto valid = tile->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::tile}.serialize(definition);
    if (!envelope) return envelope;

    const TileData& data = tile->data();
    Json blocked = Json::array();
    for (std::size_t bit = 0; bit < capability_names.size(); ++bit) {
        if ((data.movement.blocked_capabilities & (1U << bit)) != 0) {
            blocked.push_back(capability_names[bit]);
        }
    }
    const Color tint = data.visual.tint;
    const RectI bounds = data.collision.bounds;
    Json object = {
        {"size", {{"x", data.size.x}, {"y", data.size.y}}},
        {"visual", {{"visible", data.visual.visible},
                    {"tint", {{"red", tint.red}, {"green", tint.green},
                              {"blue", tint.blue}, {"alpha", tint.alpha}}}}},
        {"collision", {{"shape", shape_names[static_cast<std::size_t>(data.collision.shape)]},
                       {"bounds", {{"x", bounds.x}, {"y", bounds.y},
                                   {"width", bounds.width}, {"height", bounds.height}}},
                       {"layer", data.collision.layer},
                       {"mask", data.collision.mask}}},
        {"terrain", data.terrain},
        {"movement", {{"speed_scale", data.movement.speed_scale},
                      {"blocked_capabilities", blocked},
                      {"area", area_names[static_cast<std::size_t>(data.movement.area)]}}},
        {"layer", layer_names[static_cast<std::size_t>(data.layer)]}};
    if (data.interaction) {
        object["interaction"] = {{"action", data.interaction->action},
                                 {"range", data.interaction->range}};
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["tile"] = std::move(object);
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Tile text is not valid UTF-8."));
    }
}

Result<Definition> JsonTileDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::tile}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json* object = find_object(document.at("asset"), "tile");
    TileData data;
    if (!object || !read_data(*object, data)) {
        return Result<Definition>::failure(unreadable("A tile field is missing or invalid."));
    }
    auto tile = std::make_shared<TileDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = tile->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(tile));
}

} // namespace retroforge::core
