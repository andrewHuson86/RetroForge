#include <retroforge/core/asset_dependency_resolver.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using namespace retroforge::core;

namespace {
AssetId make_id(std::uint8_t value) {
    AssetId id;
    id.bytes.back() = value;
    return id;
}
class TestAssetDefinition final : public AssetDefinition {
public:
    explicit TestAssetDefinition(AssetMetadata metadata) : AssetDefinition(std::move(metadata)) {}
};
std::shared_ptr<const AssetDefinition> make_asset(
    std::uint8_t id, std::vector<AssetDependency> dependencies = {}) {
    AssetMetadata metadata;
    metadata.id = make_id(id);
    metadata.kind = AssetKind::sprite;
    metadata.display_name = "Asset " + std::to_string(id);
    metadata.dependencies = std::move(dependencies);
    return std::make_shared<TestAssetDefinition>(std::move(metadata));
}
void register_asset(AssetRegistry& registry, std::shared_ptr<const AssetDefinition> asset) {
    const auto registered = registry.register_asset(std::move(asset));
    REQUIRE(registered);
}
std::vector<std::uint8_t> ids_in_order(const AssetDependencyResolution& resolution) {
    std::vector<std::uint8_t> ids;
    for (const auto& asset : resolution.dependency_order) ids.push_back(asset->id().bytes.back());
    return ids;
}
} // namespace

TEST_CASE("Dependency resolver accepts an empty registry", "[assets][dependencies]") {
    const AssetRegistry registry;
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE(resolution.is_resolved());
    REQUIRE(resolution.dependency_order.empty());
    REQUIRE(resolution.missing_dependencies.empty());
    REQUIRE(resolution.cycles.empty());
}
TEST_CASE("Dependency resolver places dependencies before dependents", "[assets][dependencies]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(3, {{make_id(2), "sprite"}}));
    register_asset(registry, make_asset(2, {{make_id(1), "texture"}}));
    register_asset(registry, make_asset(1));
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE(resolution.is_resolved());
    REQUIRE((ids_in_order(resolution) == std::vector<std::uint8_t>{1, 2, 3}));
}
TEST_CASE("Dependency resolver produces deterministic order for independent assets", "[assets][dependencies]") {
    AssetRegistry first;
    register_asset(first, make_asset(9));
    register_asset(first, make_asset(2));
    register_asset(first, make_asset(5));
    AssetRegistry second;
    register_asset(second, make_asset(5));
    register_asset(second, make_asset(9));
    register_asset(second, make_asset(2));
    const auto first_result = AssetDependencyResolver::resolve(first);
    const auto second_result = AssetDependencyResolver::resolve(second);
    REQUIRE((ids_in_order(first_result) == std::vector<std::uint8_t>{2, 5, 9}));
    REQUIRE(ids_in_order(second_result) == ids_in_order(first_result));
}
TEST_CASE("Dependency resolver reports missing references with source and role", "[assets][dependencies]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(4, {{make_id(8), "texture"}}));
    register_asset(registry, make_asset(1));
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE_FALSE(resolution.is_resolved());
    REQUIRE(resolution.dependency_order.empty());
    REQUIRE(resolution.missing_dependencies.size() == 1);
    REQUIRE((resolution.missing_dependencies[0] ==
        MissingAssetDependency{make_id(4), make_id(8), "texture"}));
}
TEST_CASE("Dependency resolver reports a closed path for circular references", "[assets][dependencies]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, {{make_id(2), "next"}}));
    register_asset(registry, make_asset(2, {{make_id(3), "next"}}));
    register_asset(registry, make_asset(3, {{make_id(1), "next"}}));
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE_FALSE(resolution.is_resolved());
    REQUIRE(resolution.dependency_order.empty());
    REQUIRE(resolution.cycles.size() == 1);
    REQUIRE((resolution.cycles[0].path ==
        std::vector<AssetId>{make_id(1), make_id(2), make_id(3), make_id(1)}));
}
TEST_CASE("Dependency resolver deduplicates shared dependencies", "[assets][dependencies]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1));
    register_asset(registry, make_asset(2, {{make_id(1), "texture"}}));
    register_asset(registry, make_asset(3, {{make_id(1), "texture"}}));
    register_asset(registry, make_asset(4, {{make_id(2), "left"}, {make_id(3), "right"}}));
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE(resolution.is_resolved());
    REQUIRE((ids_in_order(resolution) == std::vector<std::uint8_t>{1, 2, 3, 4}));
}
TEST_CASE("Dependency resolver reports missing references and cycles together", "[assets][dependencies]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, {{make_id(2), "cycle"}}));
    register_asset(registry, make_asset(2, {{make_id(1), "cycle"}, {make_id(7), "missing"}}));
    const auto resolution = AssetDependencyResolver::resolve(registry);
    REQUIRE_FALSE(resolution.is_resolved());
    REQUIRE(resolution.dependency_order.empty());
    REQUIRE(resolution.missing_dependencies.size() == 1);
    REQUIRE(resolution.cycles.size() == 1);
}
