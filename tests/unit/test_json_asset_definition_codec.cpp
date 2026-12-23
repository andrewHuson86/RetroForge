#include <retroforge/core/json_asset_definition_codec.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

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

AssetMetadata make_metadata() {
    AssetMetadata metadata;
    metadata.id = make_id(1);
    metadata.kind = AssetKind::sprite;
    metadata.schema_version = {2, 1, 3};
    metadata.display_name = "Hero sprite";
    metadata.description = "Primary player character";
    metadata.dependencies = {{make_id(2), "texture"}, {make_id(3), "animation"}};
    return metadata;
}

} // namespace

TEST_CASE("JSON asset codec round-trips all common metadata", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);
    const auto original = TestAssetDefinition(make_metadata());

    const auto serialized = codec.serialize(original);
    REQUIRE(serialized);

    const auto restored = codec.deserialize(serialized.value());
    REQUIRE(restored);
    REQUIRE(restored.value()->metadata() == original.metadata());
    REQUIRE(restored.value()->kind() == AssetKind::sprite);
    REQUIRE(restored.value()->id() == make_id(1));
}

TEST_CASE("JSON asset codec emits a stable readable envelope", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);
    const auto definition = TestAssetDefinition(make_metadata());

    const auto serialized = codec.serialize(definition);
    REQUIRE(serialized);
    REQUIRE(serialized.value().find("\"format\": \"retroforge.asset\"") != std::string::npos);
    REQUIRE(serialized.value().find("\"format_version\": 1") != std::string::npos);
    REQUIRE(serialized.value().find("\"kind\": \"sprite\"") != std::string::npos);
}

TEST_CASE("JSON asset codec rejects malformed JSON and invalid roots", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);

    const auto malformed = codec.deserialize("{not-json");
    REQUIRE_FALSE(malformed);
    REQUIRE(malformed.error().category == ErrorCategory::serialization);
    REQUIRE(malformed.error().code == "invalid_json");

    const auto scalar_root = codec.deserialize("[]");
    REQUIRE_FALSE(scalar_root);
    REQUIRE(scalar_root.error().code == "invalid_document");
}

TEST_CASE("JSON asset codec validates document markers and format versions", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);

    const auto wrong_format = codec.deserialize(R"({"format":"other","format_version":1,"asset":{}})");
    REQUIRE_FALSE(wrong_format);
    REQUIRE(wrong_format.error().code == "invalid_format");

    const auto future_version = codec.deserialize(
        R"({"format":"retroforge.asset","format_version":2,"asset":{}})");
    REQUIRE_FALSE(future_version);
    REQUIRE(future_version.error().code == "unsupported_format_version");

    const auto missing_asset = codec.deserialize(
        R"({"format":"retroforge.asset","format_version":1})");
    REQUIRE_FALSE(missing_asset);
    REQUIRE(missing_asset.error().code == "missing_asset");
}

TEST_CASE("JSON asset codec rejects missing and incorrectly typed metadata", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);
    const auto invalid = codec.deserialize(
        R"({"format":"retroforge.asset","format_version":1,"asset":{"id":7}})");
    REQUIRE_FALSE(invalid);
    REQUIRE(invalid.error().code == "missing_or_invalid_id");
}

TEST_CASE("JSON asset codec enforces configured asset kind", "[assets][json]") {
    JsonAssetDefinitionCodec sprite_codec(AssetKind::sprite);
    JsonAssetDefinitionCodec texture_codec(AssetKind::texture);
    const auto definition = TestAssetDefinition(make_metadata());

    const auto serialized = sprite_codec.serialize(definition);
    REQUIRE(serialized);

    const auto wrong_decoder = texture_codec.deserialize(serialized.value());
    REQUIRE_FALSE(wrong_decoder);
    REQUIRE(wrong_decoder.error().code == "asset_kind_mismatch");

    auto texture_metadata = make_metadata();
    texture_metadata.kind = AssetKind::texture;
    const auto texture_definition = TestAssetDefinition(std::move(texture_metadata));
    const auto wrong_encoder = sprite_codec.serialize(texture_definition);
    REQUIRE_FALSE(wrong_encoder);
    REQUIRE(wrong_encoder.error().code == "asset_kind_mismatch");
}

TEST_CASE("JSON asset codec rejects invalid metadata during serialization", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);
    auto metadata = make_metadata();
    metadata.display_name = "  ";
    const auto definition = TestAssetDefinition(std::move(metadata));

    const auto serialized = codec.serialize(definition);
    REQUIRE_FALSE(serialized);
    REQUIRE(serialized.error().code == "invalid_asset_metadata");
}

TEST_CASE("JSON asset codec rejects invalid dependency data during deserialization", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);
    const auto invalid = codec.deserialize(R"({
        "format":"retroforge.asset",
        "format_version":1,
        "asset":{
            "id":"00000000-0000-0000-0000-000000000001",
            "kind":"sprite",
            "schema_version":{"major":1,"minor":0,"patch":0},
            "display_name":"Sprite",
            "description":"",
            "dependencies":[
                {"asset_id":"00000000-0000-0000-0000-000000000001","role":"self"}
            ]
        }
    })");
    REQUIRE_FALSE(invalid);
    REQUIRE(invalid.error().code == "invalid_asset_metadata");
}

TEST_CASE("JSON asset codec rejects unknown kinds and invalid schema numbers", "[assets][json]") {
    JsonAssetDefinitionCodec codec(AssetKind::sprite);
    const auto unknown_kind = codec.deserialize(R"({
        "format":"retroforge.asset","format_version":1,
        "asset":{"id":"00000000-0000-0000-0000-000000000001","kind":"custom"}
    })");
    REQUIRE_FALSE(unknown_kind);
    REQUIRE(unknown_kind.error().code == "invalid_asset_kind");

    const auto invalid_version = codec.deserialize(R"({
        "format":"retroforge.asset","format_version":1,
        "asset":{
            "id":"00000000-0000-0000-0000-000000000001",
            "kind":"sprite",
            "schema_version":{"major":-1,"minor":0,"patch":0},
            "display_name":"Sprite",
            "dependencies":[]
        }
    })");
    REQUIRE_FALSE(invalid_version);
    REQUIRE(invalid_version.error().code == "invalid_schema_version");
}
