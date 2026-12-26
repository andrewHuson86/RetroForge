#include <retroforge/core/map_piece_definition.hpp>
#include <retroforge/core/built_in_validators.hpp>
#include <string>
#include <catch2/catch_test_macros.hpp>
using namespace retroforge::core;
namespace { MapPieceDefinition make_piece(){AssetMetadata m;m.id=AssetId::generate().value();m.kind=AssetKind::map_piece;m.display_name="Room";MapPieceData d;d.map.size={4,3};d.map.layers={{"floor",TileLayer::ground,true,false,std::vector<std::uint32_t>(12)}};d.entry_points={{"north",{16,0}}};d.exit_points={{"south",{16,47}}};d.connections={{"stairs","south","north"}};d.environment={{"music","cave"}};d.triggers={{"door",{16,16},{8,8},"open_door"}};return {m,d};}}
TEST_CASE("Map pieces round trip and share immutable definitions","[map_piece]"){auto p=make_piece();JsonMapPieceDefinitionCodec c;auto s=c.serialize(p);REQUIRE(s);auto d=c.deserialize(s.value());REQUIRE(d);auto*q=dynamic_cast<const MapPieceDefinition*>(d.value().get());REQUIRE(q);CHECK(q->data()==p.data());auto shared=std::dynamic_pointer_cast<const MapPieceDefinition>(d.value());struct Instance{std::shared_ptr<const MapPieceDefinition> definition;Vec2i offset;};Instance a{shared,{0,0}},b{shared,{64,0}};CHECK(a.definition==b.definition);CHECK(a.offset!=b.offset);}
TEST_CASE("Map piece connection names and trigger bounds validate","[map_piece]"){auto p=make_piece();auto d=p.data();d.connections[0].exit_point="absent";CHECK_FALSE(MapPieceDefinition{p.metadata(),d}.validate());d=p.data();d.triggers[0].size={0,1};CHECK_FALSE(MapPieceDefinition{p.metadata(),d}.validate());}

TEST_CASE("Map piece metadata passes the common validator","[map_piece]") {
    CHECK(AssetMetadataValidator{}.validate(make_piece()).empty());
}

TEST_CASE("Map piece decoding rejects other kinds and non-integer positions","[map_piece]") {
    const JsonMapPieceDefinitionCodec codec;
    const auto text = codec.serialize(make_piece());
    REQUIRE(text);
    // Replaces the first occurrence of a field in the encoded document.
    const auto rejected = [&](const std::string& from, const std::string& to) {
        auto document = text.value();
        const auto at = document.find(from);
        REQUIRE(at != std::string::npos);
        document.replace(at, from.size(), to);
        return !codec.deserialize(document);
    };
    CHECK(rejected("\"kind\": \"map_piece\"", "\"kind\": \"map\""));
    // The first entry point is at x 16; the map's own "x" values are 4 and 16.
    const auto entries = text.value().find("\"entry_points\"");
    REQUIRE(entries != std::string::npos);
    const auto x = text.value().find("16", entries);
    REQUIRE(x != std::string::npos);
    for (const std::string value : {"1.5", "true", "18446744073709551615"}) {
        auto document = text.value();
        document.replace(x, 2, value);
        CHECK_FALSE(codec.deserialize(document));
    }
}
