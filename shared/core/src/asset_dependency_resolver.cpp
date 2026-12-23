#include <retroforge/core/asset_dependency_resolver.hpp>

#include <algorithm>
#include <functional>
#include <map>
#include <unordered_map>
#include <utility>

namespace retroforge::core {
namespace {

enum class VisitState { visiting, complete };

} // namespace

AssetDependencyResolution AssetDependencyResolver::resolve(const AssetRegistry& registry) {
    AssetDependencyResolution result;
    const auto assets = registry.enumerate();

    std::unordered_map<AssetId, std::shared_ptr<const AssetDefinition>> definitions;
    definitions.reserve(assets.size());
    for (const auto& asset : assets) {
        definitions.emplace(asset->id(), asset);
    }

    std::map<AssetId, VisitState> states;
    std::vector<AssetId> traversal_stack;

    std::function<void(AssetId)> visit = [&](AssetId current_id) {
        states.insert_or_assign(current_id, VisitState::visiting);
        traversal_stack.push_back(current_id);

        const auto current = definitions.find(current_id);
        if (current != definitions.end()) {
            auto dependencies = current->second->metadata().dependencies;
            std::sort(dependencies.begin(), dependencies.end(),
                [](const AssetDependency& lhs, const AssetDependency& rhs) {
                    return lhs.asset_id < rhs.asset_id;
                });

            for (const auto& dependency : dependencies) {
                if (!definitions.contains(dependency.asset_id)) {
                    result.missing_dependencies.push_back({
                        current_id, dependency.asset_id, dependency.role
                    });
                    continue;
                }

                const auto state = states.find(dependency.asset_id);
                if (state != states.end()) {
                    if (state->second == VisitState::visiting) {
                        const auto cycle_start = std::find(
                            traversal_stack.begin(), traversal_stack.end(), dependency.asset_id);
                        AssetDependencyCycle cycle;
                        cycle.path.assign(cycle_start, traversal_stack.end());
                        cycle.path.push_back(dependency.asset_id);
                        result.cycles.push_back(std::move(cycle));
                    }
                    continue;
                }

                visit(dependency.asset_id);
            }
        }

        traversal_stack.pop_back();
        states.insert_or_assign(current_id, VisitState::complete);
        result.dependency_order.push_back(definitions.at(current_id));
    };

    for (const auto& asset : assets) {
        if (!states.contains(asset->id())) {
            visit(asset->id());
        }
    }

    const auto missing_less = [](const MissingAssetDependency& lhs,
                                 const MissingAssetDependency& rhs) {
        if (lhs.source_asset_id != rhs.source_asset_id)
            return lhs.source_asset_id < rhs.source_asset_id;
        if (lhs.target_asset_id != rhs.target_asset_id)
            return lhs.target_asset_id < rhs.target_asset_id;
        return lhs.role < rhs.role;
    };
    std::sort(result.missing_dependencies.begin(), result.missing_dependencies.end(), missing_less);
    result.missing_dependencies.erase(
        std::unique(result.missing_dependencies.begin(), result.missing_dependencies.end()),
        result.missing_dependencies.end());

    const auto cycle_less = [](const AssetDependencyCycle& lhs, const AssetDependencyCycle& rhs) {
        return lhs.path < rhs.path;
    };
    std::sort(result.cycles.begin(), result.cycles.end(), cycle_less);
    result.cycles.erase(
        std::unique(result.cycles.begin(), result.cycles.end()),
        result.cycles.end());

    if (!result.is_resolved()) {
        // A partial order could be mistaken for a valid load sequence.
        result.dependency_order.clear();
    }

    return result;
}

} // namespace retroforge::core
