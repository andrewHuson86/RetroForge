#include <retroforge/core/built_in_validators.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using namespace retroforge::core;

namespace {
class TestAssetDefinition final : public AssetDefinition {
public:
    explicit TestAssetDefinition(AssetMetadata metadata) : AssetDefinition(std::move(metadata)) {}
};

AssetId make_id(std::uint8_t value) {
    AssetId id;
    id.bytes.back() = value;
    return id;
}

std::shared_ptr<const AssetDefinition> make_asset(
    std::uint8_t id, std::string name, std::vector<AssetDependency> dependencies = {}) {
    AssetMetadata metadata;
    metadata.id = make_id(id);
    metadata.kind = AssetKind::sprite;
    metadata.display_name = std::move(name);
    metadata.dependencies = std::move(dependencies);
    return std::make_shared<TestAssetDefinition>(std::move(metadata));
}

void register_asset(AssetRegistry& registry, std::shared_ptr<const AssetDefinition> asset) {
    const auto registered = registry.register_asset(std::move(asset));
    REQUIRE(registered);
}
} // namespace

TEST_CASE("Asset metadata validator accepts valid common metadata", "[validation][built-in]") {
    const auto asset = make_asset(1, "Hero");
    const AssetMetadataValidator validator;
    const auto result = validator.validate(*asset);
    REQUIRE(result.empty());
    REQUIRE(result.can_compile());
}

TEST_CASE("Asset metadata validator reports independent required-field failures", "[validation][built-in]") {
    AssetMetadata metadata;
    metadata.kind = AssetKind::unknown;
    metadata.schema_version.major = 0;
    metadata.display_name = "  ";
    const auto asset = std::make_shared<TestAssetDefinition>(std::move(metadata));

    const AssetMetadataValidator validator;
    const auto result = validator.validate(*asset);
    REQUIRE(result.count(ValidationSeverity::error) == 4);
    REQUIRE_FALSE(result.can_compile());
    REQUIRE(result.messages()[0].code == "asset.metadata.id.null");
    REQUIRE(result.messages()[1].code == "asset.metadata.kind.invalid");
    REQUIRE(result.messages()[2].code == "asset.metadata.schema_version.invalid");
    REQUIRE(result.messages()[3].code == "asset.metadata.display_name.empty");
}

TEST_CASE("Asset metadata validator reports all dependency metadata issues", "[validation][built-in]") {
    AssetMetadata metadata;
    metadata.id = make_id(1);
    metadata.kind = AssetKind::sprite;
    metadata.display_name = "Hero";
    metadata.dependencies = {
        {AssetId{}, "texture"},
        {make_id(1), "self"},
        {make_id(2), " "},
        {make_id(2), "duplicate"}
    };
    const auto asset = std::make_shared<TestAssetDefinition>(std::move(metadata));

    const AssetMetadataValidator validator;
    const auto result = validator.validate(*asset);
    REQUIRE(result.count(ValidationSeverity::error) == 4);
    REQUIRE(result.messages()[0].code == "asset.metadata.dependency.id.null");
    REQUIRE(result.messages()[1].code == "asset.metadata.dependency.self");
    REQUIRE(result.messages()[2].code == "asset.metadata.dependency.role.empty");
    REQUIRE(result.messages()[3].code == "asset.metadata.dependency.duplicate");
}

TEST_CASE("Dependency graph validator reports missing targets with source context", "[validation][built-in]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, "Hero", {{make_id(9), "texture"}}));

    const AssetDependencyGraphValidator validator;
    const auto result = validator.validate(registry);
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].code == "project.dependency.missing");
    REQUIRE(result.messages()[0].asset_id == make_id(1));
    REQUIRE(result.messages()[0].field_path == "dependencies");
    REQUIRE_FALSE(result.can_compile());
}

TEST_CASE("Dependency graph validator reports directed cycles", "[validation][built-in]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, "A", {{make_id(2), "next"}}));
    register_asset(registry, make_asset(2, "B", {{make_id(1), "next"}}));

    const AssetDependencyGraphValidator validator;
    const auto result = validator.validate(registry);
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].code == "project.dependency.cycle");
    REQUIRE(result.messages()[0].message.find(" -> ") != std::string::npos);
    REQUIRE_FALSE(result.can_compile());
}

TEST_CASE("Dependency graph validator accepts complete acyclic graphs", "[validation][built-in]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, "Texture"));
    register_asset(registry, make_asset(2, "Sprite", {{make_id(1), "texture"}}));

    const AssetDependencyGraphValidator validator;
    const auto result = validator.validate(registry);
    REQUIRE(result.empty());
    REQUIRE(result.can_compile());
}

TEST_CASE("Built-in validators integrate with the project validation runner", "[validation][built-in]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, "Hero", {{make_id(8), "texture"}}));

    const std::vector<std::shared_ptr<const IObjectValidator>> object_validators{
        std::make_shared<AssetMetadataValidator>()};
    const std::vector<std::shared_ptr<const IProjectValidator>> project_validators{
        std::make_shared<AssetDependencyGraphValidator>()};

    const auto result = ValidationRunner::validate_project(registry, object_validators, project_validators);
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].code == "project.dependency.missing");
    REQUIRE_FALSE(result.can_compile());
}
