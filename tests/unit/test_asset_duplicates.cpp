#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include <retroforge/editor/asset_duplicates.hpp>

using retroforge::core::AssetId;
using retroforge::core::AssetKind;
using retroforge::editor::AssetInfo;
using retroforge::editor::find_duplicate_content;
using retroforge::editor::find_duplicate_names;

namespace {

AssetId id_of(std::uint8_t value) {
    AssetId id;
    id.bytes[0] = value;
    return id;
}

AssetInfo asset(std::uint8_t id, std::string name, AssetKind kind = AssetKind::unknown) {
    AssetInfo info;
    info.metadata.id = id_of(id);
    info.metadata.kind = kind;
    info.metadata.display_name = std::move(name);
    return info;
}

AssetInfo with_document(std::uint8_t id, std::string document) {
    AssetInfo info = asset(id, "");
    info.document = std::move(document);
    return info;
}

} // namespace

TEST_CASE("Duplicate names are grouped in input order") {
    const std::vector<AssetInfo> assets{
        asset(1, "Key"), asset(2, "Door"), asset(3, "door"), asset(4, "KEY"), asset(5, "Map")};
    const auto groups = find_duplicate_names(assets);
    REQUIRE(groups.size() == 2);
    CHECK(groups[0] == std::vector<AssetId>{id_of(1), id_of(4)});
    CHECK(groups[1] == std::vector<AssetId>{id_of(2), id_of(3)});
}

TEST_CASE("Different kinds and empty names are not duplicates") {
    const std::vector<AssetInfo> assets{
        asset(1, "Key"), asset(2, "Key", static_cast<AssetKind>(1)), asset(3, ""), asset(4, "")};
    CHECK(find_duplicate_names(assets).empty());
    CHECK(find_duplicate_names({}).empty());
}

TEST_CASE("Duplicate content ignores identity, member order and formatting") {
    const std::vector<AssetInfo> assets{
        with_document(1, R"({"asset":{"id":"a","display_name":"A","kind":"tile","n":1}})"),
        with_document(2, R"({"asset":{"kind":"tile","n":2}})"),
        with_document(3, R"({ "asset": { "n": 1, "kind": "tile", "description": "copy" } })"),
        with_document(4, R"({"asset":{"kind":"sprite","n":1}})")};
    const auto groups = find_duplicate_content(assets);
    REQUIRE(groups.size() == 1);
    CHECK(groups[0] == std::vector<AssetId>{id_of(1), id_of(3)});
}

TEST_CASE("Documents that are not JSON assets are not content duplicates") {
    const std::vector<AssetInfo> assets{
        with_document(1, ""), with_document(2, ""), with_document(3, "{}"),
        with_document(4, "{}"), with_document(5, R"({"asset":1})"), with_document(6, R"({"asset":1})")};
    CHECK(find_duplicate_content(assets).empty());
    CHECK(find_duplicate_content({}).empty());
}
