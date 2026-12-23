#include <retroforge/core/validation.hpp>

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
std::shared_ptr<const AssetDefinition> make_asset(std::uint8_t id, std::string name) {
    AssetMetadata metadata;
    metadata.id.bytes.back() = id;
    metadata.kind = AssetKind::sprite;
    metadata.display_name = std::move(name);
    return std::make_shared<TestAssetDefinition>(std::move(metadata));
}
class RequiredNameValidator final : public IObjectValidator {
public:
    ValidationResult validate(const AssetDefinition& asset) const override {
        ValidationResult result;
        if (asset.metadata().display_name == "invalid")
            result.add({ValidationSeverity::error, "asset.name.invalid", "Asset name is invalid.",
                        std::nullopt, "AssetDefinition", "display_name", {}});
        return result;
    }
};
class DescriptionWarningValidator final : public IObjectValidator {
public:
    ValidationResult validate(const AssetDefinition& asset) const override {
        ValidationResult result;
        if (asset.metadata().description.empty())
            result.add({ValidationSeverity::warning, "asset.description.empty", "Asset description is empty."});
        return result;
    }
};
class MinimumAssetCountValidator final : public IProjectValidator {
public:
    ValidationResult validate(const AssetRegistry& registry) const override {
        ValidationResult result;
        if (registry.size() < 2)
            result.add({ValidationSeverity::error, "project.assets.too_few",
                        "The project must contain at least two assets."});
        return result;
    }
};
void register_asset(AssetRegistry& registry, std::shared_ptr<const AssetDefinition> asset) {
    const auto registered = registry.register_asset(std::move(asset));
    REQUIRE(registered);
}
} // namespace

TEST_CASE("Validation result starts empty and permits compilation", "[validation]") {
    const ValidationResult result;
    REQUIRE(result.empty());
    REQUIRE(result.size() == 0);
    REQUIRE(result.can_compile());
    REQUIRE_FALSE(result.has_errors());
    REQUIRE_FALSE(result.has_warnings());
}
TEST_CASE("Validation warnings remain distinguishable and do not block compilation", "[validation]") {
    ValidationResult result;
    result.add({ValidationSeverity::warning, "asset.description.empty", "Description is empty."});
    result.add({ValidationSeverity::info, "asset.reviewed", "Asset was reviewed."});
    REQUIRE(result.has_warnings());
    REQUIRE_FALSE(result.has_errors());
    REQUIRE(result.can_compile());
    REQUIRE(result.count(ValidationSeverity::warning) == 1);
    REQUIRE(result.count(ValidationSeverity::info) == 1);
}
TEST_CASE("Validation errors prevent compilation", "[validation]") {
    ValidationResult result;
    result.add({ValidationSeverity::error, "asset.id.invalid", "Asset ID is invalid."});
    REQUIRE(result.has_errors());
    REQUIRE_FALSE(result.can_compile());
    REQUIRE(result.count(ValidationSeverity::error) == 1);
}
TEST_CASE("Validation aggregation retains multiple messages and severity counts", "[validation]") {
    ValidationResult first;
    first.add({ValidationSeverity::warning, "warning.one", "First warning."});
    ValidationResult second;
    second.add({ValidationSeverity::error, "error.one", "First error."});
    second.add({ValidationSeverity::error, "error.two", "Second error."});
    first.append(second);
    REQUIRE(first.size() == 3);
    REQUIRE(first.count(ValidationSeverity::warning) == 1);
    REQUIRE(first.count(ValidationSeverity::error) == 2);
    REQUIRE_FALSE(first.can_compile());
}
TEST_CASE("Object validators can report several asset issues together", "[validation]") {
    const auto asset = make_asset(1, "invalid");
    const std::vector<std::shared_ptr<const IObjectValidator>> validators{
        std::make_shared<RequiredNameValidator>(), std::make_shared<DescriptionWarningValidator>()};
    const auto result = ValidationRunner::validate_asset(asset, validators);
    REQUIRE(result.size() == 2);
    REQUIRE(result.has_errors());
    REQUIRE(result.has_warnings());
    REQUIRE_FALSE(result.can_compile());
    REQUIRE(result.messages()[0].asset_id == asset->id());
    REQUIRE(result.messages()[1].asset_id == asset->id());
}
TEST_CASE("Object validation handles null assets and null validators", "[validation]") {
    const std::vector<std::shared_ptr<const IObjectValidator>> validators{
        std::shared_ptr<const IObjectValidator>{}};
    const auto null_asset = ValidationRunner::validate_asset(nullptr, validators);
    REQUIRE(null_asset.size() == 1);
    REQUIRE(null_asset.messages()[0].code == "validation.null_asset");
    const auto asset = make_asset(2, "valid");
    const auto null_validator = ValidationRunner::validate_asset(asset, validators);
    REQUIRE(null_validator.size() == 1);
    REQUIRE(null_validator.messages()[0].code == "validation.null_object_validator");
    REQUIRE(null_validator.messages()[0].asset_id == asset->id());
}
TEST_CASE("Project validation aggregates object and project validators", "[validation]") {
    AssetRegistry registry;
    register_asset(registry, make_asset(1, "invalid"));
    register_asset(registry, make_asset(2, "valid"));
    const std::vector<std::shared_ptr<const IObjectValidator>> object_validators{
        std::make_shared<RequiredNameValidator>(), std::make_shared<DescriptionWarningValidator>()};
    const std::vector<std::shared_ptr<const IProjectValidator>> project_validators{
        std::make_shared<MinimumAssetCountValidator>()};
    const auto result = ValidationRunner::validate_project(registry, object_validators, project_validators);
    REQUIRE(result.size() == 3);
    REQUIRE(result.count(ValidationSeverity::error) == 1);
    REQUIRE(result.count(ValidationSeverity::warning) == 2);
    REQUIRE_FALSE(result.can_compile());
}
TEST_CASE("Project validation reports null project validators", "[validation]") {
    const AssetRegistry registry;
    const std::vector<std::shared_ptr<const IObjectValidator>> object_validators;
    const std::vector<std::shared_ptr<const IProjectValidator>> project_validators{
        std::shared_ptr<const IProjectValidator>{}};
    const auto result = ValidationRunner::validate_project(registry, object_validators, project_validators);
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].code == "validation.null_project_validator");
    REQUIRE_FALSE(result.can_compile());
}
TEST_CASE("Formatted diagnostics include severity, code, asset, field, and message", "[validation]") {
    ValidationResult result;
    ValidationMessage message;
    message.severity = ValidationSeverity::error;
    message.code = "asset.name.invalid";
    message.message = "Display name is required.";
    message.asset_id = AssetId{};
    message.field_path = "display_name";
    message.file_path = "assets/hero.json";
    message.object_type = "Sprite";
    result.add(std::move(message));
    const auto formatted = format_diagnostics(result);
    REQUIRE(formatted.find("[ERROR]") != std::string::npos);
    REQUIRE(formatted.find("asset.name.invalid") != std::string::npos);
    REQUIRE(formatted.find("assets/hero.json:display_name") != std::string::npos);
    REQUIRE(formatted.find("Sprite") != std::string::npos);
    REQUIRE(formatted.find("Display name is required.") != std::string::npos);
}
TEST_CASE("Diagnostic formatting preserves insertion order", "[validation]") {
    ValidationResult result;
    result.add({ValidationSeverity::warning, "warning.first", "First."});
    result.add({ValidationSeverity::error, "error.second", "Second."});
    const auto formatted = format_diagnostics(result);
    REQUIRE(formatted.find("warning.first") < formatted.find("error.second"));
}
