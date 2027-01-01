#include <retroforge/editor/asset_duplicates.hpp>

#include <cstddef>
#include <map>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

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

std::vector<std::vector<core::AssetId>> find_duplicate_content(std::span<const AssetInfo> assets) {
    std::map<std::string, std::size_t> indices;
    std::vector<std::vector<core::AssetId>> groups;
    for (const auto& info : assets) {
        // nlohmann::json sorts object members, so equal content dumps equally.
        auto document = nlohmann::json::parse(info.document, nullptr, false);
        if (!document.is_object() || !document.contains("asset") || !document["asset"].is_object())
            continue;
        auto& asset = document["asset"];
        asset.erase("id");
        asset.erase("display_name");
        asset.erase("description");
        const auto [found, added] = indices.try_emplace(document.dump(), groups.size());
        if (added) groups.emplace_back();
        groups[found->second].push_back(info.metadata.id);
    }
    std::erase_if(groups, [](const auto& group) { return group.size() < 2; });
    return groups;
}

} // namespace retroforge::editor
