#pragma once

#include <cstddef>
#include <memory>
#include <unordered_map>
#include <vector>

#include <retroforge/core/asset_model.hpp>

namespace retroforge::core {

// Owns immutable asset definitions, not runtime instances. Registry access is
// intentionally single-threaded; synchronization belongs to its owning subsystem.
class AssetRegistry {
public:
    [[nodiscard]] Result<void> register_asset(
        std::shared_ptr<const AssetDefinition> definition);

    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> find(
        AssetId id) const;

    [[nodiscard]] std::vector<std::shared_ptr<const AssetDefinition>> enumerate() const;
    [[nodiscard]] std::size_t size() const noexcept { return assets_.size(); }
    [[nodiscard]] bool empty() const noexcept { return assets_.empty(); }
    void clear() noexcept { assets_.clear(); }

private:
    std::unordered_map<AssetId, std::shared_ptr<const AssetDefinition>> assets_;
};

} // namespace retroforge::core
