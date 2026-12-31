#include <retroforge/core/json_asset_definition_codec.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;

constexpr const char* kFormatName = "retroforge.asset";
constexpr std::uint32_t kFormatVersion = 1;

Error serialization_error(std::string code, std::string message) {
    return {ErrorCategory::serialization, std::move(code), std::move(message)};
}

const char* asset_kind_name(AssetKind kind) noexcept {
    switch (kind) {
    case AssetKind::texture: return "texture";
    case AssetKind::sprite: return "sprite";
    case AssetKind::animation: return "animation";
    case AssetKind::map: return "map";
    case AssetKind::entity_definition: return "entity_definition";
    case AssetKind::item_definition: return "item_definition";
    case AssetKind::audio: return "audio";
    case AssetKind::tile: return "tile";
    case AssetKind::map_piece: return "map_piece";
    case AssetKind::currency_definition: return "currency_definition";
    case AssetKind::equipment_definition: return "equipment_definition";
    case AssetKind::equipment_layout: return "equipment_layout";
    case AssetKind::character_definition: return "character_definition";
    case AssetKind::container_definition: return "container_definition";
    case AssetKind::reputation_definition: return "reputation_definition";
    case AssetKind::quest_definition: return "quest_definition";
    case AssetKind::event_definition: return "event_definition";
    case AssetKind::trigger_definition: return "trigger_definition";
    case AssetKind::progression_definition: return "progression_definition";
    case AssetKind::ability_definition: return "ability_definition";
    case AssetKind::skill_tree_definition: return "skill_tree_definition";
    case AssetKind::effect_definition: return "effect_definition";
    case AssetKind::spell_definition: return "spell_definition";
    case AssetKind::recipe_definition: return "recipe_definition";
    case AssetKind::dialogue_definition: return "dialogue_definition";
    case AssetKind::sequence_definition: return "sequence_definition";
    case AssetKind::instrument_definition: return "instrument_definition";
    case AssetKind::sound_effect_definition: return "sound_effect_definition";
    case AssetKind::music_definition: return "music_definition";
    case AssetKind::unknown: return nullptr;
    }
    return nullptr;
}

bool parse_asset_kind(const std::string& value, AssetKind& kind) noexcept {
    for (const auto candidate : {
             AssetKind::texture, AssetKind::sprite, AssetKind::animation,
             AssetKind::map, AssetKind::entity_definition,
             AssetKind::item_definition, AssetKind::audio, AssetKind::tile, AssetKind::map_piece,
             AssetKind::currency_definition, AssetKind::equipment_definition,
             AssetKind::equipment_layout,
             AssetKind::character_definition, AssetKind::container_definition,
             AssetKind::reputation_definition, AssetKind::quest_definition,
             AssetKind::event_definition, AssetKind::trigger_definition,
             AssetKind::progression_definition,
             AssetKind::ability_definition, AssetKind::skill_tree_definition,
             AssetKind::effect_definition, AssetKind::spell_definition,
             AssetKind::recipe_definition, AssetKind::dialogue_definition,
             AssetKind::sequence_definition, AssetKind::instrument_definition,
             AssetKind::sound_effect_definition, AssetKind::music_definition}) {
        if (value == asset_kind_name(candidate)) {
            kind = candidate;
            return true;
        }
    }
    return false;
}

bool read_string(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) {
        return false;
    }
    output = it->get<std::string>();
    return true;
}

bool read_u32(const Json& value, std::uint32_t& output) {
    if (!value.is_number_integer()) {
        return false;
    }

    if (value.is_number_unsigned()) {
        const auto number = value.get<std::uint64_t>();
        if (number > std::numeric_limits<std::uint32_t>::max()) {
            return false;
        }
        output = static_cast<std::uint32_t>(number);
        return true;
    }

    const auto number = value.get<std::int64_t>();
    if (number < 0 ||
        static_cast<std::uint64_t>(number) > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = static_cast<std::uint32_t>(number);
    return true;
}

Result<AssetMetadata> parse_metadata(const Json& asset) {
    if (!asset.is_object()) {
        return Result<AssetMetadata>::failure(serialization_error(
            "invalid_asset_object", "The document asset member must be a JSON object."));
    }

    AssetMetadata metadata;
    std::string id_text;
    std::string kind_text;
    if (!read_string(asset, "id", id_text)) {
        return Result<AssetMetadata>::failure(serialization_error(
            "missing_or_invalid_id", "Asset id must be a string."));
    }
    const auto parsed_id = AssetId::parse(id_text);
    if (!parsed_id) {
        return Result<AssetMetadata>::failure(serialization_error(
            "invalid_asset_id", "Asset id must use the canonical UUID representation."));
    }
    metadata.id = parsed_id.value();

    if (!read_string(asset, "kind", kind_text) ||
        !parse_asset_kind(kind_text, metadata.kind)) {
        return Result<AssetMetadata>::failure(serialization_error(
            "invalid_asset_kind", "Asset kind is missing or is not a supported concrete kind."));
    }

    const auto schema_it = asset.find("schema_version");
    if (schema_it == asset.end() || !schema_it->is_object()) {
        return Result<AssetMetadata>::failure(serialization_error(
            "missing_schema_version", "schema_version must be an object."));
    }
    const auto major_it = schema_it->find("major");
    const auto minor_it = schema_it->find("minor");
    const auto patch_it = schema_it->find("patch");
    if (major_it == schema_it->end() || minor_it == schema_it->end() ||
        patch_it == schema_it->end() ||
        !read_u32(*major_it, metadata.schema_version.major) ||
        !read_u32(*minor_it, metadata.schema_version.minor) ||
        !read_u32(*patch_it, metadata.schema_version.patch)) {
        return Result<AssetMetadata>::failure(serialization_error(
            "invalid_schema_version", "Schema version must contain non-negative 32-bit major, minor, and patch values."));
    }

    if (!read_string(asset, "display_name", metadata.display_name)) {
        return Result<AssetMetadata>::failure(serialization_error(
            "missing_or_invalid_display_name", "display_name must be a string."));
    }

    const auto description_it = asset.find("description");
    if (description_it != asset.end()) {
        if (!description_it->is_string()) {
            return Result<AssetMetadata>::failure(serialization_error(
                "invalid_description", "description must be a string when provided."));
        }
        metadata.description = description_it->get<std::string>();
    }

    const auto dependencies_it = asset.find("dependencies");
    if (dependencies_it == asset.end() || !dependencies_it->is_array()) {
        return Result<AssetMetadata>::failure(serialization_error(
            "missing_or_invalid_dependencies", "dependencies must be an array."));
    }

    for (const auto& dependency_json : *dependencies_it) {
        if (!dependency_json.is_object()) {
            return Result<AssetMetadata>::failure(serialization_error(
                "invalid_dependency", "Each dependency must be a JSON object."));
        }

        std::string dependency_id_text;
        std::string role;
        if (!read_string(dependency_json, "asset_id", dependency_id_text) ||
            !read_string(dependency_json, "role", role)) {
            return Result<AssetMetadata>::failure(serialization_error(
                "invalid_dependency", "Each dependency requires string asset_id and role fields."));
        }

        const auto dependency_id = AssetId::parse(dependency_id_text);
        if (!dependency_id) {
            return Result<AssetMetadata>::failure(serialization_error(
                "invalid_dependency_id", "Dependency asset_id must use the canonical UUID representation."));
        }
        metadata.dependencies.push_back({dependency_id.value(), std::move(role)});
    }

    const auto validation = metadata.validate();
    if (!validation) {
        return Result<AssetMetadata>::failure(serialization_error(
            "invalid_asset_metadata", validation.error().message));
    }
    return Result<AssetMetadata>::success(std::move(metadata));
}

class MetadataAssetDefinition final : public AssetDefinition {
public:
    explicit MetadataAssetDefinition(AssetMetadata metadata)
        : AssetDefinition(std::move(metadata)) {}
};

} // namespace

JsonAssetDefinitionCodec::JsonAssetDefinitionCodec(AssetKind supported_kind) noexcept
    : supported_kind_(supported_kind) {}

AssetKind JsonAssetDefinitionCodec::supported_kind() const noexcept {
    return supported_kind_;
}

Result<std::string> JsonAssetDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    if (asset_kind_name(supported_kind_) == nullptr) {
        return Result<std::string>::failure(serialization_error(
            "unsupported_asset_kind", "The JSON codec must be configured for a concrete asset kind."));
    }
    if (definition.kind() != supported_kind_) {
        return Result<std::string>::failure(serialization_error(
            "asset_kind_mismatch", "The asset definition kind does not match this codec."));
    }

    const auto validation = definition.metadata().validate();
    if (!validation) {
        return Result<std::string>::failure(serialization_error(
            "invalid_asset_metadata", validation.error().message));
    }

    Json asset;
    asset["id"] = definition.id().to_string();
    asset["kind"] = asset_kind_name(definition.kind());
    asset["schema_version"] = {
        {"major", definition.metadata().schema_version.major},
        {"minor", definition.metadata().schema_version.minor},
        {"patch", definition.metadata().schema_version.patch}
    };
    asset["display_name"] = definition.metadata().display_name;
    asset["description"] = definition.metadata().description;
    asset["dependencies"] = Json::array();
    for (const auto& dependency : definition.metadata().dependencies) {
        asset["dependencies"].push_back({
            {"asset_id", dependency.asset_id.to_string()},
            {"role", dependency.role}
        });
    }

    Json document;
    document["format"] = kFormatName;
    document["format_version"] = kFormatVersion;
    document["asset"] = std::move(asset);
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception& exception) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(serialization_error(
            "invalid_text", std::string("Unable to write asset JSON: ") + exception.what()));
    }
}

Result<std::shared_ptr<const AssetDefinition>> JsonAssetDefinitionCodec::deserialize(
    std::string_view serialized) const {
    if (asset_kind_name(supported_kind_) == nullptr) {
        return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
            "unsupported_asset_kind", "The JSON codec must be configured for a concrete asset kind."));
    }

    try {
        const auto document = Json::parse(serialized.begin(), serialized.end());
        if (!document.is_object()) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
                "invalid_document", "The JSON document root must be an object."));
        }

        std::string format;
        if (!read_string(document, "format", format) || format != kFormatName) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
                "invalid_format", "The document format marker is missing or unsupported."));
        }

        const auto version_it = document.find("format_version");
        std::uint32_t format_version{};
        if (version_it == document.end() || !read_u32(*version_it, format_version)) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
                "invalid_format_version", "format_version must be a non-negative 32-bit integer."));
        }
        if (format_version != kFormatVersion) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
                "unsupported_format_version", "This build does not support the document format version."));
        }

        const auto asset_it = document.find("asset");
        if (asset_it == document.end()) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
                "missing_asset", "The document must contain an asset object."));
        }

        auto metadata = parse_metadata(*asset_it);
        if (!metadata) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(metadata.error());
        }
        if (metadata.value().kind != supported_kind_) {
            return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
                "asset_kind_mismatch", "The serialized asset kind does not match this codec."));
        }

        std::shared_ptr<const AssetDefinition> definition =
            std::make_shared<MetadataAssetDefinition>(std::move(metadata).value());
        return Result<std::shared_ptr<const AssetDefinition>>::success(std::move(definition));
    } catch (const nlohmann::json::exception& exception) {
        return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
            "invalid_json", std::string("Unable to parse asset JSON: ") + exception.what()));
    } catch (const std::exception& exception) {
        return Result<std::shared_ptr<const AssetDefinition>>::failure(serialization_error(
            "deserialization_failure", std::string("Unable to deserialize asset: ") + exception.what()));
    }
}

} // namespace retroforge::core
