#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

struct TextureData {
    // PNG path from the project root, UTF-8, '/' separated. Empty: no image yet.
    std::string file;

    friend bool operator==(const TextureData&, const TextureData&) = default;
};

class TextureDefinition final : public AssetDefinition {
public:
    TextureDefinition(AssetMetadata metadata, TextureData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const TextureData& data() const noexcept { return data_; }
    // Checks the path's form only; the file system is not touched.
    [[nodiscard]] Result<void> validate() const;

private:
    TextureData data_;
};

// Reports TextureDefinition::validate() through the validation framework.
class TextureDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// The common asset document with an optional "texture" object.
class JsonTextureDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
