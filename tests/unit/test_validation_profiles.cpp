#include <retroforge/core/built_in_validators.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using namespace retroforge::core;

namespace {
class ProfileTestAsset final : public AssetDefinition {
public:
    explicit ProfileTestAsset(AssetMetadata metadata) : AssetDefinition(std::move(metadata)) {}
};

AssetId profile_id(std::uint8_t value) {
    AssetId id;
    id.bytes.back() = value;
    return id;
}

std::shared_ptr<const AssetDefinition> profile_asset(
    std::uint8_t id, std::string name, std::vector<AssetDependency> dependencies = {}) {
    AssetMetadata metadata;
    metadata.id = profile_id(id);
    metadata.kind = AssetKind::sprite;
    metadata.display_name = std::move(name);
    metadata.dependencies = std::move(dependencies);
    return std::make_shared<ProfileTestAsset>(std::move(metadata));
}

void add_asset(AssetRegistry& registry, std::shared_ptr<const AssetDefinition> asset) {
    const auto added = registry.register_asset(std::move(asset));
    REQUIRE(added);
}
} // namespace

TEST_CASE("Validation profile rejects an empty diagnostic code", "[validation][profiles]") {
    ValidationProfile profile;
    const auto configured = profile.configure_rule("", {false, std::nullopt});
    REQUIRE_FALSE(configured);
    REQUIRE(configured.error().category == ErrorCategory::invalid_argument);
    REQUIRE(configured.error().code == "validation.profile.empty_rule_code");
}

TEST_CASE("Validation profile can disable rules and override severity", "[validation][profiles]") {
    ValidationResult input;
    input.add({ValidationSeverity::error, "asset.payload.invalid", "Payload is invalid."});
    input.add({ValidationSeverity::warning, "asset.description.empty", "Description is empty."});
    input.add({ValidationSeverity::info, "asset.reviewed", "Asset was reviewed."});

    ValidationProfile profile("test");
    REQUIRE(profile.configure_rule("asset.payload.invalid", {false, std::nullopt}));
    REQUIRE(profile.configure_rule("asset.description.empty", {true, ValidationSeverity::error}));

    const auto output = profile.apply(input);
    REQUIRE(output.size() == 2);
    REQUIRE(output.messages()[0].code == "asset.description.empty");
    REQUIRE(output.messages()[0].severity == ValidationSeverity::error);
    REQUIRE(output.messages()[1].code == "asset.reviewed");
    REQUIRE(output.messages()[1].severity == ValidationSeverity::info);
    REQUIRE_FALSE(output.can_compile());
}

TEST_CASE("Unconfigured validation codes retain their original behavior", "[validation][profiles]") {
    ValidationResult input;
    input.add({ValidationSeverity::warning, "custom.rule.warning", "A warning."});

    const ValidationProfile profile("custom");
    const auto output = profile.apply(input);
    REQUIRE(output.size() == 1);
    REQUIRE(output.messages()[0].severity == ValidationSeverity::warning);
    REQUIRE(output.can_compile());
}

TEST_CASE("Editor profile keeps dependency issues visible as non-blocking warnings", "[validation][profiles]") {
    AssetRegistry registry;
    add_asset(registry, profile_asset(1, "Hero", {
        {profile_id(9), "missing_texture"}, {profile_id(2), "related_sprite"}}));
    add_asset(registry, profile_asset(2, "Other", {{profile_id(1), "related_sprite"}}));
    const std::vector<std::shared_ptr<const IObjectValidator>> object_rules{
        std::make_shared<AssetMetadataValidator>()};
    const std::vector<std::shared_ptr<const IProjectValidator>> project_rules{
        std::make_shared<AssetDependencyGraphValidator>()};

    const auto profile = ValidationProfile::editor();
    const auto result = ValidationRunner::validate_project(
        registry, object_rules, project_rules, profile);

    REQUIRE(profile.name() == "editor");
    REQUIRE(result.size() == 2);
    REQUIRE(result.count(ValidationSeverity::warning) == 2);
    REQUIRE(result.messages()[0].code == "project.dependency.missing");
    REQUIRE(result.messages()[1].code == "project.dependency.cycle");
    REQUIRE(result.can_compile());
}

TEST_CASE("Build profile treats dependency issues as compilation-blocking errors", "[validation][profiles]") {
    AssetRegistry registry;
    add_asset(registry, profile_asset(1, "Hero", {{profile_id(9), "texture"}}));
    const std::vector<std::shared_ptr<const IObjectValidator>> object_rules;
    const std::vector<std::shared_ptr<const IProjectValidator>> project_rules{
        std::make_shared<AssetDependencyGraphValidator>()};

    const auto result = ValidationRunner::validate_project(
        registry, object_rules, project_rules, ValidationProfile::build());
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].severity == ValidationSeverity::error);
    REQUIRE_FALSE(result.can_compile());
}

TEST_CASE("Runtime profile retains strict dependency validation", "[validation][profiles]") {
    AssetRegistry registry;
    add_asset(registry, profile_asset(1, "Hero", {{profile_id(9), "texture"}}));
    const std::vector<std::shared_ptr<const IObjectValidator>> object_rules;
    const std::vector<std::shared_ptr<const IProjectValidator>> project_rules{
        std::make_shared<AssetDependencyGraphValidator>()};

    const auto profile = ValidationProfile::runtime();
    const auto result = ValidationRunner::validate_project(
        registry, object_rules, project_rules, profile);
    REQUIRE(profile.name() == "runtime");
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].severity == ValidationSeverity::error);
    REQUIRE_FALSE(result.can_compile());
}

TEST_CASE("Validation runner applies profiles to object diagnostics", "[validation][profiles]") {
    AssetMetadata metadata;
    metadata.id = profile_id(1);
    metadata.kind = AssetKind::unknown;
    metadata.display_name = "Invalid";
    const auto asset = std::make_shared<ProfileTestAsset>(std::move(metadata));
    const std::vector<std::shared_ptr<const IObjectValidator>> validators{
        std::make_shared<AssetMetadataValidator>()};

    ValidationProfile profile("metadata-review");
    REQUIRE(profile.configure_rule("asset.metadata.kind.invalid",
                                   {true, ValidationSeverity::warning}));
    const auto result = ValidationRunner::validate_asset(asset, validators, profile);
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].severity == ValidationSeverity::warning);
    REQUIRE(result.can_compile());
}

TEST_CASE("Validation runner applies disabled rules to project diagnostics", "[validation][profiles]") {
    AssetRegistry registry;
    add_asset(registry, profile_asset(1, "Hero", {{profile_id(9), "texture"}}));
    const std::vector<std::shared_ptr<const IObjectValidator>> object_rules;
    const std::vector<std::shared_ptr<const IProjectValidator>> project_rules{
        std::make_shared<AssetDependencyGraphValidator>()};

    ValidationProfile profile("minimal");
    REQUIRE(profile.configure_rule("project.dependency.missing", {false, std::nullopt}));
    const auto result = ValidationRunner::validate_project(
        registry, object_rules, project_rules, profile);
    REQUIRE(result.empty());
    REQUIRE(result.can_compile());
}
