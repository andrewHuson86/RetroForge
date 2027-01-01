#include <retroforge/editor/asset_duplicates.hpp>

#include <cstddef>
#include <map>
#include <string>
#include <utility>

namespace retroforge::editor {

std::vector<std::vector<core::AssetId>> find_duplicate_names(std::span<const AssetInfo> assets) {
    std::map<std::pair<core::AssetKind, std::string>, std::size_t> indices;
    std::vector<std::vector<core::AssetId>> groups;
    for (const auto& asset : assets) {
        std::string name = asset.metadata.display_name;
        if (name.empty()) continue;
        for (char& c : name) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        const auto [found, added] =
            indices.try_emplace({asset.metadata.kind, std::move(name)}, groups.size());
        if (added) groups.emplace_back();
        groups[found->second].push_back(asset.metadata.id);
    }
    std::erase_if(groups, [](const auto& group) { return group.size() < 2; });
    return groups;
}

} // namespace retroforge::editor
