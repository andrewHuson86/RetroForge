#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/enums.hpp>
#include <retroforge/core/identifiers.hpp>
#include <retroforge/core/result.hpp>

namespace retroforge::core {

struct AssetDependency {
    AssetId asset_id;
    std::string role;

    friend bool operator==(const AssetDependency&, const AssetDependency&) = default;
};

struct AssetMetadata {
    AssetId id;
    AssetKind kind{AssetKind::unknown};
    VersionId schema_version{1, 0, 0};
    std::string display_name;
    std::string description;
    std::vector<AssetDependency> dependencies;

    [[nodiscard]] Result<void> validate() const;
    friend bool operator==(const AssetMetadata&, const AssetMetadata&) = default;
};

// Definitions describe reusable project data. They do not contain mutable,
// per-playthrough state or represent objects instantiated in a running game.
class AssetDefinition {
public:
    virtual ~AssetDefinition() = default;

    [[nodiscard]] const AssetMetadata& metadata() const noexcept { return metadata_; }
    [[nodiscard]] AssetId id() const noexcept { return metadata_.id; }
    [[nodiscard]] AssetKind kind() const noexcept { return metadata_.kind; }

protected:
    explicit AssetDefinition(AssetMetadata metadata) : metadata_(std::move(metadata)) {}

private:
    AssetMetadata metadata_;
};

// Format-independent contract. A JSON implementation is introduced in Phase 2.2.
class IAssetDefinitionCodec {
public:
    virtual ~IAssetDefinitionCodec() = default;

    [[nodiscard]] virtual AssetKind supported_kind() const noexcept = 0;
    [[nodiscard]] virtual Result<std::string> serialize(
        const AssetDefinition& definition) const = 0;
    [[nodiscard]] virtual Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const = 0;
};

} // namespace retroforge::core
