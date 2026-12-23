#include <retroforge/core/asset_registry.hpp>

#include <algorithm>
#include <utility>

namespace retroforge::core {
namespace {

Error registry_error(ErrorCategory category, std::string code, std::string message) {
    return {category, std::move(code), std::move(message)};
}

} // namespace

Result<void> AssetRegistry::register_asset(
    std::shared_ptr<const AssetDefinition> definition) {
    if (!definition)
        return Result<void>::failure(registry_error(
            ErrorCategory::invalid_argument, "null_asset_definition",
            "Cannot register a null asset definition."));

    const auto validation = definition->metadata().validate();
    if (!validation) return validation;

    const auto asset_id = definition->id();
    if (assets_.contains(asset_id))
        return Result<void>::failure(registry_error(
            ErrorCategory::already_exists, "duplicate_asset_id",
            "An asset with ID " + asset_id.to_string() + " is already registered."));

    assets_.emplace(asset_id, std::move(definition));
    return Result<void>::success();
}

Result<std::shared_ptr<const AssetDefinition>> AssetRegistry::find(AssetId id) const {
    if (id.is_null())
        return Result<std::shared_ptr<const AssetDefinition>>::failure(registry_error(
            ErrorCategory::invalid_argument, "invalid_asset_id",
            "Cannot look up an asset using a null ID."));

    const auto it = assets_.find(id);
    if (it == assets_.end())
        return Result<std::shared_ptr<const AssetDefinition>>::failure(registry_error(
            ErrorCategory::not_found, "asset_not_found",
            "No asset is registered with ID " + id.to_string() + "."));

    return Result<std::shared_ptr<const AssetDefinition>>::success(it->second);
}

std::vector<std::shared_ptr<const AssetDefinition>> AssetRegistry::enumerate() const {
    std::vector<std::shared_ptr<const AssetDefinition>> result;
    result.reserve(assets_.size());
    for (const auto& [id, definition] : assets_) {
        (void)id;
        result.push_back(definition);
    }
    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    return result;
}

} // namespace retroforge::core
