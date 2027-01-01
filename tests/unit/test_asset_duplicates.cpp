#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include <retroforge/editor/asset_duplicates.hpp>

using retroforge::core::AssetId;
using retroforge::core::AssetKind;
using retroforge::editor::AssetInfo;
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
