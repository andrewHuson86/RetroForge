#include <retroforge/core/texture_definition.hpp>

#include <algorithm>

#include <nlohmann/json.hpp>

#include <retroforge/core/json_asset_definition_codec.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_texture", std::move(message)};
}

// The same rules on every platform, so a project moves between them.
bool is_image_path(std::string_view path) {
    if (std::any_of(path.begin(), path.end(), [](unsigned char ch) {
            return ch < 0x20 || ch == '\\' || ch == ':';
        }))
        return false;
    std::size_t start = 0;
    while (true) {
        const auto end = path.find('/', start);
        const auto part = path.substr(start, end == std::string_view::npos ? end : end - start);
        if (part.empty() || part == "." || part == "..") return false;
        if (end == std::string_view::npos) break;
        start = end + 1;
    }
    if (path.size() < 4) return false;
    std::string extension(path.substr(path.size() - 4));
    for (auto& ch : extension)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return extension == ".png";
}

} // namespace

Result<void> TextureDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::texture)
        return Result<void>::failure({ErrorCategory::invalid_argument, "invalid_asset_kind",
            "A texture definition must have the texture kind."});
    if (!data_.file.empty() && !is_image_path(data_.file))
        return Result<void>::failure({ErrorCategory::invalid_argument, "invalid_texture_file",
            "A texture file must be a relative, '/' separated \".png\" path inside the project."});
    return Result<void>::success();
}

ValidationResult TextureDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* texture = dynamic_cast<const TextureDefinition*>(&asset);
    if (texture == nullptr || !texture->metadata().validate()) return result;
    if (const auto valid = texture->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.texture." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = texture->id();
        message.object_type = "TextureDefinition";
        result.add(std::move(message));
    }
    return result;
}

AssetKind JsonTextureDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::texture;
}

Result<std::string> JsonTextureDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* texture = dynamic_cast<const TextureDefinition*>(&definition);
    if (texture == nullptr)
        return Result<std::string>::failure(unreadable("The asset is not a texture definition."));
    if (const auto valid = texture->validate(); !valid)
        return Result<std::string>::failure(unreadable(valid.error().message));
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::texture}.serialize(definition);
    if (!envelope || texture->data().file.empty()) return envelope;
    try {
        Json document = Json::parse(envelope.value());
        document["asset"]["texture"] = {{"file", texture->data().file}};
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception& exception) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable(exception.what()));
    }
}

Result<Definition> JsonTextureDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::texture}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    TextureData data;
    if (const auto found = asset.find("texture"); found != asset.end()) {
        if (!found->is_object() || !found->contains("file") || !(*found)["file"].is_string() ||
            (*found)["file"].get<std::string>().empty())
            return Result<Definition>::failure(
                unreadable("A texture object needs a non-empty file string."));
        data.file = (*found)["file"].get<std::string>();
    }
    auto texture = std::make_shared<TextureDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = texture->validate(); !valid)
        return Result<Definition>::failure(unreadable(valid.error().message));
    return Result<Definition>::success(std::move(texture));
}

} // namespace retroforge::core
