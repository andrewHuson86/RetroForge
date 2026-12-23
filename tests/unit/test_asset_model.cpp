#include <retroforge/core/asset_registry.hpp>

#include <memory>
#include <string>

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
    explicit TestAssetDefinition(AssetMetadata metadata)
        : AssetDefinition(std::move(metadata)) {}
};

AssetMetadata make_metadata(std::uint8_t id, std::string name = "Test asset") {
    AssetMetadata metadata;
    metadata.id = make_id(id);
    metadata.kind = AssetKind::sprite;
    metadata.schema_version = {1, 0, 0};
    metadata.display_name = std::move(name);
    return metadata;
}

} // namespace

TEST_CASE("Asset metadata validates required fields", "[assets][metadata]") {
    auto valid = make_metadata(1);
    REQUIRE(valid.validate());

    auto null_id = valid;
    null_id.id = {};
    REQUIRE_FALSE(null_id.validate());
    REQUIRE(null_id.validate().error().code == "invalid_asset_id");

    auto unknown_kind = valid;
    unknown_kind.kind = AssetKind::unknown;
    REQUIRE_FALSE(unknown_kind.validate());

    auto invalid_version = valid;
    invalid_version.schema_version = {0, 1, 0};
    REQUIRE_FALSE(invalid_version.validate());

    auto empty_name = valid;
    empty_name.display_name = "  \t ";
    REQUIRE_FALSE(empty_name.validate());
}

TEST_CASE("Asset metadata validates dependency references", "[assets][metadata]") {
    auto metadata = make_metadata(1);
    metadata.dependencies.push_back({make_id(2), "texture"});
    REQUIRE(metadata.validate());

    auto self_reference = metadata;
    self_reference.dependencies = {{self_reference.id, "sprite"}};
    REQUIRE_FALSE(self_reference.validate());

    auto duplicate = metadata;
    duplicate.dependencies.push_back({make_id(2), "alternate"});
    REQUIRE_FALSE(duplicate.validate());

    auto null_reference = metadata;
    null_reference.dependencies = {{AssetId{}, "texture"}};
    REQUIRE_FALSE(null_reference.validate());

    auto empty_role = metadata;
    empty_role.dependencies = {{make_id(3), " "}};
    REQUIRE_FALSE(empty_role.validate());
}

TEST_CASE("Asset registry registers and finds definitions by stable ID", "[assets][registry]") {
    AssetRegistry registry;
    auto definition = std::make_shared<TestAssetDefinition>(make_metadata(1));

    REQUIRE(registry.empty());
    REQUIRE(registry.register_asset(definition));
    REQUIRE(registry.size() == 1);

    const auto found = registry.find(make_id(1));
    REQUIRE(found);
    REQUIRE(found.value()->id() == make_id(1));
    REQUIRE(found.value()->metadata().display_name == "Test asset");
}

TEST_CASE("Asset registry rejects duplicate and invalid definitions", "[assets][registry]") {
    AssetRegistry registry;
    auto first = std::make_shared<TestAssetDefinition>(make_metadata(1));
    auto duplicate = std::make_shared<TestAssetDefinition>(make_metadata(1));

    REQUIRE(registry.register_asset(first));
    const auto duplicate_result = registry.register_asset(duplicate);
    REQUIRE_FALSE(duplicate_result);
    REQUIRE(duplicate_result.error().category == ErrorCategory::already_exists);
    REQUIRE(duplicate_result.error().code == "duplicate_asset_id");

    const auto null_result = registry.register_asset(nullptr);
    REQUIRE_FALSE(null_result);

    auto invalid = make_metadata(2);
    invalid.id = {};
    REQUIRE_FALSE(registry.register_asset(std::make_shared<TestAssetDefinition>(invalid)));
    REQUIRE(registry.size() == 1);
}

TEST_CASE("Asset registry reports missing and null lookup IDs", "[assets][registry]") {
    AssetRegistry registry;

    const auto missing = registry.find(make_id(7));
    REQUIRE_FALSE(missing);
    REQUIRE(missing.error().category == ErrorCategory::not_found);

    const auto null_id = registry.find(AssetId{});
    REQUIRE_FALSE(null_id);
    REQUIRE(null_id.error().category == ErrorCategory::invalid_argument);
}

TEST_CASE("Asset enumeration has deterministic ID order", "[assets][registry]") {
    AssetRegistry registry;
    REQUIRE(registry.register_asset(std::make_shared<TestAssetDefinition>(make_metadata(9, "Nine"))));
    REQUIRE(registry.register_asset(std::make_shared<TestAssetDefinition>(make_metadata(2, "Two"))));
    REQUIRE(registry.register_asset(std::make_shared<TestAssetDefinition>(make_metadata(5, "Five"))));

    const auto assets = registry.enumerate();
    REQUIRE(assets.size() == 3);
    REQUIRE(assets[0]->id() == make_id(2));
    REQUIRE(assets[1]->id() == make_id(5));
    REQUIRE(assets[2]->id() == make_id(9));
}

TEST_CASE("Asset definitions expose immutable metadata separately from runtime state", "[assets][architecture]") {
    const auto definition = std::make_shared<TestAssetDefinition>(make_metadata(4, "Hero sprite"));
    std::shared_ptr<const AssetDefinition> shared_definition = definition;

    REQUIRE(shared_definition->kind() == AssetKind::sprite);
    REQUIRE(shared_definition->metadata().display_name == "Hero sprite");
    // The definition contract contains only reusable metadata and dependency references;
    // mutable entity or playthrough state is deliberately not part of this type.
}
