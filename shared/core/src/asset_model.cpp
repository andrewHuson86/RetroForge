#include <retroforge/core/asset_model.hpp>

#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace retroforge::core {
namespace {

Error invalid_metadata(std::string code, std::string message) {
    return {ErrorCategory::invalid_argument, std::move(code), std::move(message)};
}

bool has_non_whitespace(std::string_view value) {
    return std::any_of(value.begin(), value.end(), [](unsigned char ch) {
        return std::isspace(ch) == 0;
    });
}

} // namespace

Result<void> AssetMetadata::validate() const {
    if (id.is_null())
        return Result<void>::failure(invalid_metadata(
            "invalid_asset_id", "Asset metadata must contain a non-null asset ID."));
    if (kind == AssetKind::unknown)
        return Result<void>::failure(invalid_metadata(
            "invalid_asset_kind", "Asset metadata must specify a concrete asset kind."));
    if (schema_version.major == 0)
        return Result<void>::failure(invalid_metadata(
            "invalid_schema_version", "Asset schema major version must be at least 1."));
    if (!has_non_whitespace(display_name))
        return Result<void>::failure(invalid_metadata(
            "invalid_display_name", "Asset display name must not be empty or whitespace."));

    std::unordered_set<AssetId> dependency_ids;
    for (const auto& dependency : dependencies) {
        if (dependency.asset_id.is_null())
            return Result<void>::failure(invalid_metadata(
                "invalid_dependency_id", "Asset dependencies must use non-null asset IDs."));
        if (dependency.asset_id == id)
            return Result<void>::failure(invalid_metadata(
                "self_dependency", "An asset cannot directly depend on itself."));
        if (!has_non_whitespace(dependency.role))
            return Result<void>::failure(invalid_metadata(
                "invalid_dependency_role", "Asset dependency roles must not be empty or whitespace."));
        if (!dependency_ids.insert(dependency.asset_id).second)
            return Result<void>::failure(invalid_metadata(
                "duplicate_dependency", "An asset cannot list the same dependency more than once."));
    }

    return Result<void>::success();
}

} // namespace retroforge::core
