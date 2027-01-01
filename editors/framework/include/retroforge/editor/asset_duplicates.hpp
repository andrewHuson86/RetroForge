#pragma once

// Finds assets that are likely duplicates. Reads only; see AssetOperations::query.

#include <span>
#include <vector>

#include <retroforge/editor/asset_operations.hpp>

namespace retroforge::editor {

// Groups of two or more assets with the same kind and display name
// (case-insensitive for ASCII). Empty names are ignored. Each group keeps the
// input order, and groups are ordered by their first asset.
[[nodiscard]] std::vector<std::vector<core::AssetId>>
find_duplicate_names(std::span<const AssetInfo> assets);

} // namespace retroforge::editor
