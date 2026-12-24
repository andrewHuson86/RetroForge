#include <retroforge/core/sprite_definition.hpp>

#include <retroforge/core/json_asset_definition_codec.hpp>

#include <cstdint>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error invalid(std::string code, std::string message) {
    return {ErrorCategory::invalid_argument, std::move(code), std::move(message)};
}

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_sprite", std::move(message)};
}

bool read_i32(const Json& object, const char* key, std::int32_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) {
        return false;
    }
    // Large unsigned values wrap negative here and are rejected below.
    const auto number = it->get<std::int64_t>();
    if (number < std::numeric_limits<std::int32_t>::min() ||
        number > std::numeric_limits<std::int32_t>::max() ||
        (it->is_number_unsigned() && number < 0)) {
        return false;
    }
    output = static_cast<std::int32_t>(number);
    return true;
}

bool read_vec(const Json& object, const char* key, Vec2i& output) {
    const auto it = object.find(key);
    return it != object.end() && it->is_object() &&
           read_i32(*it, "x", output.x) && read_i32(*it, "y", output.y);
}

bool read_bool(const Json& object, const char* key, bool& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_boolean()) {
        return false;
    }
    output = it->get<bool>();
    return true;
}

Json write_vec(Vec2i value) {
    return {{"x", value.x}, {"y", value.y}};
}

} // namespace

Result<AssetId> SpriteDefinition::texture_id() const {
    const AssetDependency* found = nullptr;
    for (const auto& dependency : metadata().dependencies) {
        if (dependency.role != sprite_texture_role) {
            continue;
        }
        if (found != nullptr) {
            found = nullptr;
            break;
        }
        found = &dependency;
    }
    if (found == nullptr) {
        return Result<AssetId>::failure(invalid(
            "invalid_sprite_texture", "A sprite needs exactly one texture dependency."));
    }
    return Result<AssetId>::success(found->asset_id);
}

Result<void> SpriteDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) {
        return common;
    }
    if (kind() != AssetKind::sprite) {
        return Result<void>::failure(invalid(
            "invalid_asset_kind", "A sprite definition must have the sprite kind."));
    }
    if (const auto texture = texture_id(); !texture) {
        return Result<void>::failure(texture.error());
    }
    const RectI& source = data_.source;
    if (source != RectI{} &&
        (source.x < 0 || source.y < 0 || source.width <= 0 || source.height <= 0)) {
        return Result<void>::failure(invalid(
            "invalid_sprite_source",
            "Sprite source must be all zero or a positive, non-negative rectangle."));
    }
    const Vec2i size = data_.display_size;
    if (size != Vec2i{} && (size.x <= 0 || size.y <= 0)) {
        return Result<void>::failure(invalid(
            "invalid_sprite_size", "Sprite display size must be zero or positive."));
    }
    return Result<void>::success();
}

ValidationResult SpriteDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* sprite = dynamic_cast<const SpriteDefinition*>(&asset);
    if (sprite == nullptr || !sprite->metadata().validate()) {
        return result;
    }
    if (const auto valid = sprite->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.sprite." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = sprite->id();
        message.object_type = "SpriteDefinition";
        result.add(std::move(message));
    }
    return result;
}

AssetKind JsonSpriteDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::sprite;
}

Result<std::string> JsonSpriteDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* sprite = dynamic_cast<const SpriteDefinition*>(&definition);
    if (sprite == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a sprite definition."));
    }
    if (const auto valid = sprite->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::sprite}.serialize(definition);
    if (!envelope) {
        return envelope;
    }
    const SpriteData& data = sprite->data();
    Json document = Json::parse(envelope.value());
    document["asset"]["sprite"] = {
        {"source", {{"x", data.source.x}, {"y", data.source.y},
                    {"width", data.source.width}, {"height", data.source.height}}},
        {"display_size", write_vec(data.display_size)},
        {"origin", write_vec(data.origin)},
        {"offset", write_vec(data.offset)},
        {"flip_horizontal", data.flip_horizontal},
        {"flip_vertical", data.flip_vertical}};
    return Result<std::string>::success(document.dump(2));
}

Result<Definition> JsonSpriteDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::sprite}.deserialize(serialized);
    if (!envelope) {
        return envelope;
    }
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto found = asset.find("sprite");
    SpriteData data;
    if (found == asset.end() || !found->is_object()) {
        return Result<Definition>::failure(unreadable("The asset has no sprite object."));
    }
    const auto source = found->find("source");
    if (source == found->end() || !source->is_object() ||
        !read_i32(*source, "x", data.source.x) ||
        !read_i32(*source, "y", data.source.y) ||
        !read_i32(*source, "width", data.source.width) ||
        !read_i32(*source, "height", data.source.height) ||
        !read_vec(*found, "display_size", data.display_size) ||
        !read_vec(*found, "origin", data.origin) ||
        !read_vec(*found, "offset", data.offset) ||
        !read_bool(*found, "flip_horizontal", data.flip_horizontal) ||
        !read_bool(*found, "flip_vertical", data.flip_vertical)) {
        return Result<Definition>::failure(unreadable("A sprite field is missing or invalid."));
    }
    auto sprite = std::make_shared<SpriteDefinition>(envelope.value()->metadata(), data);
    if (const auto valid = sprite->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(sprite));
}

} // namespace retroforge::core
