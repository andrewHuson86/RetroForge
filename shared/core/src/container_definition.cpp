#include <retroforge/core/container_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_container", std::move(message)};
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
bool read_number(const Json& value, Number& output) {
    if (!value.is_number_unsigned()) return false;
    const auto number = value.get<std::uint64_t>();
    if (number > std::numeric_limits<Number>::max()) return false;
    output = static_cast<Number>(number);
    return true;
}

bool read_data(const Json& object, ContainerData& data) {
    for (const char* key : {"contents", "max_stacks", "max_weight", "locked", "consume_key",
                            "auto_collect"}) {
        if (!object.contains(key)) return false;
    }
    if (!object["contents"].is_object() || !read_number(object["max_stacks"], data.max_stacks) ||
        !read_number(object["max_weight"], data.max_weight) || !object["locked"].is_boolean() ||
        !object["consume_key"].is_boolean() || !object["auto_collect"].is_boolean()) {
        return false;
    }
    for (const auto& [name, value] : object["contents"].items()) {
        if (!read_number(value, data.contents[name])) return false;
    }
    data.locked = object["locked"].get<bool>();
    data.consume_key = object["consume_key"].get<bool>();
    data.auto_collect = object["auto_collect"].get<bool>();
    return true;
}

} // namespace

std::optional<AssetId> ContainerDefinition::key_id() const {
    return dependency(metadata(), container_key_role);
}

std::optional<AssetId> ContainerDefinition::sprite_id() const {
    return dependency(metadata(), container_sprite_role);
}

std::optional<AssetId> ContainerDefinition::open_animation_id() const {
    return dependency(metadata(), container_open_animation_role);
}

std::optional<AssetId> ContainerDefinition::content_id(std::string_view name) const {
    return dependency(metadata(), std::string(container_content_prefix) + std::string(name));
}

Result<void> ContainerDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::container_definition) {
        return reject("invalid_asset_kind",
                      "A container definition must have the container_definition kind.");
    }
    std::set<std::string> roles;
    std::size_t contents = 0;
    for (const auto& entry : metadata().dependencies) {
        const bool content = entry.role.starts_with(container_content_prefix) &&
                             !blank(entry.role.substr(container_content_prefix.size()));
        const bool single = entry.role == container_key_role ||
                            entry.role == container_sprite_role ||
                            entry.role == container_open_animation_role;
        if ((!content && !single) || !roles.insert(entry.role).second) {
            return reject("invalid_container_reference",
                          "A container has an unknown or repeated dependency role.");
        }
        if (content) ++contents;
    }
    for (const auto& [name, quantity] : data_.contents) {
        if (quantity == 0 || !content_id(name)) {
            return reject("invalid_container_contents",
                          "Contents need a positive quantity and an item dependency.");
        }
    }
    if (contents != data_.contents.size()) {
        return reject("invalid_container_contents", "A content dependency has no quantity.");
    }
    if ((data_.locked || data_.consume_key) && !key_id()) {
        return reject("invalid_container_lock", "A lock needs a key.");
    }
    return Result<void>::success();
}

ValidationResult ContainerDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* container = dynamic_cast<const ContainerDefinition*>(&asset);
    if (container == nullptr || !asset.metadata().validate()) return result;
    if (const auto valid = container->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.container." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = asset.id();
        message.object_type = "ContainerDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult ContainerReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        if (dynamic_cast<const ContainerDefinition*>(asset.get()) == nullptr) continue;
        for (const auto& entry : asset->metadata().dependencies) {
            const auto found = registry.find(entry.asset_id);
            if (!found) continue;
            const auto kind = found.value()->kind();
            const bool item = entry.role == container_key_role ||
                              entry.role.starts_with(container_content_prefix);
            const bool wrong =
                (item && kind != AssetKind::item_definition) ||
                (entry.role == container_sprite_role && kind != AssetKind::sprite) ||
                (entry.role == container_open_animation_role && kind != AssetKind::animation);
            if (!wrong) continue;
            ValidationMessage message;
            message.code = "project.container.invalid_reference";
            message.message = "The asset for role " + entry.role + " has the wrong kind.";
            message.asset_id = asset->id();
            message.object_type = "ContainerDefinition";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonContainerDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::container_definition;
}

Result<std::string> JsonContainerDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* container = dynamic_cast<const ContainerDefinition*>(&definition);
    if (container == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a container."));
    }
    if (const auto valid = container->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{definition.kind()}.serialize(definition);
    if (!envelope) return envelope;
    const ContainerData& data = container->data();
    Json document = Json::parse(envelope.value());
    document["asset"]["container"] = {{"contents", data.contents},
                                      {"max_stacks", data.max_stacks},
                                      {"max_weight", data.max_weight},
                                      {"locked", data.locked},
                                      {"consume_key", data.consume_key},
                                      {"auto_collect", data.auto_collect}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Container text is not valid UTF-8."));
    }
}

Result<Definition> JsonContainerDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::container_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("container");
    ContainerData data;
    if (object == asset.end() || !object->is_object() || !read_data(*object, data)) {
        return Result<Definition>::failure(
            unreadable("A container field is missing or invalid."));
    }
    auto made = std::make_shared<ContainerDefinition>(envelope.value()->metadata(),
                                                      std::move(data));
    if (const auto valid = made->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(made));
}

} // namespace retroforge::core
