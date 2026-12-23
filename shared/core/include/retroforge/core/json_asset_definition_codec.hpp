#pragma once

#include <memory>
#include <string>
#include <string_view>

#include <retroforge/core/asset_model.hpp>

namespace retroforge::core {

// Serializes the common AssetMetadata envelope as JSON. The current asset
// model has no typed payload contract, so this codec deliberately persists
// metadata and dependency references only.
class JsonAssetDefinitionCodec final : public IAssetDefinitionCodec {
public:
    explicit JsonAssetDefinitionCodec(AssetKind supported_kind) noexcept;

    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;

private:
    AssetKind supported_kind_;
};

} // namespace retroforge::core
