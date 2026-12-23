#pragma once

#include <memory>
#include <string>
#include <vector>

#include <retroforge/core/asset_registry.hpp>

namespace retroforge::core {

struct MissingAssetDependency {
    AssetId source_asset_id;
    AssetId target_asset_id;
    std::string role;
    friend bool operator==(const MissingAssetDependency&, const MissingAssetDependency&) = default;
};

struct AssetDependencyCycle {
    // The first ID is repeated at the end to close the directed path.
    std::vector<AssetId> path;
    friend bool operator==(const AssetDependencyCycle&, const AssetDependencyCycle&) = default;
};

struct AssetDependencyResolution {
    std::vector<std::shared_ptr<const AssetDefinition>> dependency_order;
    std::vector<MissingAssetDependency> missing_dependencies;
    std::vector<AssetDependencyCycle> cycles;

    [[nodiscard]] bool is_resolved() const noexcept {
        return missing_dependencies.empty() && cycles.empty();
    }
};

class AssetDependencyResolver {
public:
    // Resolves every registered asset. Traversal and diagnostics are deterministic
    // by ascending AssetId; the registry is not modified.
    [[nodiscard]] static AssetDependencyResolution resolve(const AssetRegistry& registry);
};

} // namespace retroforge::core
