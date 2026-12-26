#include <retroforge/core/character_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

// In movement_capability bit order.
constexpr std::array<std::string_view, 5> capability_names{"walk", "jump", "swim", "climb",
                                                           "run"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_character", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

std::optional<AssetId> dependency(const AssetMetadata& metadata, std::string_view role) {
    for (const auto& entry : metadata.dependencies) {
        if (entry.role == role) return entry.asset_id;
    }
    return std::nullopt;
}

template <typename Number>
bool read_number(const Json& object, const char* key, Number& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_unsigned()) return false;
    const auto number = it->get<std::uint64_t>();
    if (number > std::numeric_limits<Number>::max()) return false;
    output = static_cast<Number>(number);
    return true;
}

bool read_data(const Json& object, CharacterData& data) {
    if (!read_number(object, "max_health", data.max_health) ||
        !read_number(object, "max_stacks", data.max_stacks) ||
        !read_number(object, "max_weight", data.max_weight)) {
        return false;
    }
    const auto statistics = object.find("statistics");
    const auto capabilities = object.find("movement_capabilities");
    const auto interactions = object.find("interactions");
    const auto behavior = object.find("behavior");
    if (statistics == object.end() || !statistics->is_object() || capabilities == object.end() ||
        !capabilities->is_array() || interactions == object.end() || !interactions->is_array() ||
        behavior == object.end() || !behavior->is_string()) {
        return false;
    }
    for (const auto& [name, value] : statistics->items()) {
        if (!value.is_number_integer() ||
            (value.is_number_unsigned() &&
             value.get<std::uint64_t>() >
                 static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))) {
            return false;
        }
        data.statistics[name] = value.get<std::int64_t>();
    }
    data.movement_capabilities = 0;
    for (const auto& value : *capabilities) {
        if (!value.is_string()) return false;
        const auto name = std::find(capability_names.begin(), capability_names.end(),
                                    value.get<std::string>());
        if (name == capability_names.end()) return false;
        data.movement_capabilities |= 1U << (name - capability_names.begin());
    }
    for (const auto& value : *interactions) {
        if (!value.is_string()) return false;
        data.interactions.push_back(value.get<std::string>());
    }
    data.behavior = behavior->get<std::string>();
    return true;
}

} // namespace

std::optional<AssetId> CharacterDefinition::layout_id() const {
    return dependency(metadata(), character_layout_role);
}

std::optional<AssetId> CharacterDefinition::sprite_id() const {
    return dependency(metadata(), character_sprite_role);
}

std::optional<AssetId> CharacterDefinition::animation_id(std::string_view name) const {
    return dependency(metadata(),
                      std::string(character_animation_prefix) + std::string(name));
}

Result<void> CharacterDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::character_definition) {
        return reject("invalid_asset_kind",
                      "A character definition must have the character_definition kind.");
    }
    std::set<std::string> roles;
    std::size_t layouts = 0;
    for (const auto& entry : metadata().dependencies) {
        const bool animation = entry.role.starts_with(character_animation_prefix) &&
                               !blank(entry.role.substr(character_animation_prefix.size()));
        const bool single =
            entry.role == character_layout_role || entry.role == character_sprite_role;
        if ((!animation && !single) || !roles.insert(entry.role).second) {
            return reject("invalid_character_reference",
                          "A character has an unknown or repeated dependency role.");
        }
        if (entry.role == character_layout_role) ++layouts;
    }
    if (layouts != 1) {
        return reject("invalid_character_reference", "A character needs one equipment layout.");
    }
    for (const auto& entry : data_.statistics) {
        if (blank(entry.first)) {
            return reject("invalid_character_statistic", "Statistic names must not be blank.");
        }
    }
    if (data_.max_health == 0) {
        return reject("invalid_character_health", "Maximum health must be at least 1.");
    }
    if ((data_.movement_capabilities & ~movement_capability::all) != 0) {
        return reject("invalid_character_movement", "Unknown movement capability.");
    }
    std::set<std::string> seen;
    for (const auto& name : data_.interactions) {
        if (blank(name) || !seen.insert(name).second) {
            return reject("invalid_character_interaction",
                          "Interactions need unique, non-blank names.");
        }
    }
    return Result<void>::success();
}

ValidationResult CharacterDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* character = dynamic_cast<const CharacterDefinition*>(&asset);
    if (character == nullptr || !asset.metadata().validate()) return result;
    if (const auto valid = character->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.character." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = asset.id();
        message.object_type = "CharacterDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult CharacterReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        if (dynamic_cast<const CharacterDefinition*>(asset.get()) == nullptr) continue;
        for (const auto& entry : asset->metadata().dependencies) {
            const auto found = registry.find(entry.asset_id);
            if (!found) continue;
            const auto kind = found.value()->kind();
            const bool wrong =
                (entry.role == character_layout_role && kind != AssetKind::equipment_layout) ||
                (entry.role == character_sprite_role && kind != AssetKind::sprite) ||
                (entry.role.starts_with(character_animation_prefix) &&
                 kind != AssetKind::animation);
            if (!wrong) continue;
            ValidationMessage message;
            message.code = "project.character.invalid_reference";
            message.message = "The asset for role " + entry.role + " has the wrong kind.";
            message.asset_id = asset->id();
            message.object_type = "CharacterDefinition";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonCharacterDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::character_definition;
}

Result<std::string> JsonCharacterDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* character = dynamic_cast<const CharacterDefinition*>(&definition);
    if (character == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a character."));
    }
    if (const auto valid = character->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{definition.kind()}.serialize(definition);
    if (!envelope) return envelope;
    const CharacterData& data = character->data();
    Json capabilities = Json::array();
    for (std::size_t bit = 0; bit < capability_names.size(); ++bit) {
        if ((data.movement_capabilities & (1U << bit)) != 0) {
            capabilities.push_back(capability_names[bit]);
        }
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["character"] = {{"statistics", data.statistics},
                                      {"max_health", data.max_health},
                                      {"movement_capabilities", std::move(capabilities)},
                                      {"interactions", data.interactions},
                                      {"behavior", data.behavior},
                                      {"max_stacks", data.max_stacks},
                                      {"max_weight", data.max_weight}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Character text is not valid UTF-8."));
    }
}

Result<Definition> JsonCharacterDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::character_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("character");
    CharacterData data;
    if (object == asset.end() || !object->is_object() || !read_data(*object, data)) {
        return Result<Definition>::failure(
            unreadable("A character field is missing or invalid."));
    }
    auto made = std::make_shared<CharacterDefinition>(envelope.value()->metadata(),
                                                      std::move(data));
    if (const auto valid = made->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(made));
}

} // namespace retroforge::core
