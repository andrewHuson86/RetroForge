#include <retroforge/core/map_piece_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <set>
#include <cstdint>
#include <climits>
#include <stdexcept>
namespace retroforge::core {
namespace {
using J=nlohmann::ordered_json; using Def=std::shared_ptr<const AssetDefinition>;
Error bad(std::string s){return {ErrorCategory::invalid_argument,"invalid_map_piece",std::move(s)};}
Error unread(std::string s){return {ErrorCategory::serialization,"invalid_map_piece",std::move(s)};}
bool blank(const std::string& s){return std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isspace(c)!=0;});}
J vec(Vec2i p){return {{"x",p.x},{"y",p.y}};}
Vec2i read_vec(const J& j){for(const char* k:{"x","y"}){const J& v=j.at(k);if(!v.is_number_integer()||(v.is_number_unsigned()&&v.get<std::uint64_t>()>INT32_MAX))throw std::runtime_error("number");}auto x=j.at("x").get<std::int64_t>(),y=j.at("y").get<std::int64_t>(); if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX) throw std::runtime_error("range"); return {static_cast<int>(x),static_cast<int>(y)};}
J points(const std::vector<MapPiecePoint>& ps){J a=J::array();for(auto&p:ps)a.push_back({{"name",p.name},{"position",vec(p.position)}});return a;}
std::vector<MapPiecePoint> read_points(const J& a){std::vector<MapPiecePoint> r;for(auto&j:a)r.push_back({j.at("name").get<std::string>(),read_vec(j.at("position"))});return r;}
}
Result<void> MapPieceDefinition::validate() const {
 if(!metadata().validate()) return Result<void>::failure(bad("Invalid common asset metadata."));
 if(kind()!=AssetKind::map_piece) return Result<void>::failure(bad("A map piece needs map_piece asset kind."));
 auto m=metadata();m.kind=AssetKind::map; if(auto v=MapDefinition{m,data_.map}.validate();!v)return Result<void>::failure(bad(v.error().message));
 auto w=std::int64_t{data_.map.size.x}*data_.map.tile_size.x,h=std::int64_t{data_.map.size.y}*data_.map.tile_size.y;
 auto check=[&](const auto& ps){std::set<std::string> n;for(auto&p:ps)if(blank(p.name)||!n.insert(p.name).second||p.position.x<0||p.position.y<0||p.position.x>=w||p.position.y>=h)return false;return true;};
 if(!check(data_.entry_points)||!check(data_.exit_points))return Result<void>::failure(bad("Entry/exit points must have unique names and lie inside the piece."));
 std::set<std::string> names;for(auto&c:data_.connections){bool e=std::any_of(data_.exit_points.begin(),data_.exit_points.end(),[&](auto&p){return p.name==c.exit_point;});bool i=std::any_of(data_.entry_points.begin(),data_.entry_points.end(),[&](auto&p){return p.name==c.entry_point;});if(blank(c.name)||!names.insert(c.name).second||!e||!i)return Result<void>::failure(bad("Connections must be unique and reference an existing exit and entry."));}
 names.clear();for(auto&t:data_.triggers)if(blank(t.name)||!names.insert(t.name).second||blank(t.action)||t.position.x<0||t.position.y<0||t.size.x<=0||t.size.y<=0||std::int64_t{t.position.x}+t.size.x>w||std::int64_t{t.position.y}+t.size.y>h)return Result<void>::failure(bad("Triggers need unique names, an action, and positive bounds inside the piece."));
 for(auto&[k,v]:data_.environment)if(blank(k)||blank(v))return Result<void>::failure(bad("Environmental setting keys and values must not be blank."));
 return Result<void>::success();
}
ValidationResult MapPieceDefinitionValidator::validate(const AssetDefinition& a) const {ValidationResult r;auto*p=dynamic_cast<const MapPieceDefinition*>(&a);if(p)if(auto v=p->validate();!v){ValidationMessage m;m.code="asset.map_piece.invalid";m.message=v.error().message;m.asset_id=p->id();m.object_type="MapPieceDefinition";r.add(std::move(m));}return r;}
AssetKind JsonMapPieceDefinitionCodec::supported_kind() const noexcept{return AssetKind::map_piece;}
Result<std::string> JsonMapPieceDefinitionCodec::serialize(const AssetDefinition& a) const {
 auto*p=dynamic_cast<const MapPieceDefinition*>(&a);if(!p)return Result<std::string>::failure(unread("Not a map piece."));if(auto v=p->validate();!v)return Result<std::string>::failure(unread(v.error().message));
 auto meta=p->metadata();meta.kind=AssetKind::map;MapDefinition map(meta,p->data().map);auto encoded=JsonMapDefinitionCodec{}.serialize(map);if(!encoded)return encoded;
 try{J doc=J::parse(encoded.value());doc["asset"]["kind"]="map_piece";auto&d=p->data();J entries=points(d.entry_points),exits=points(d.exit_points),con=J::array(),tr=J::array(),env=J::object();for(auto&c:d.connections)con.push_back({{"name",c.name},{"exit_point",c.exit_point},{"entry_point",c.entry_point}});for(auto&t:d.triggers)tr.push_back({{"name",t.name},{"position",vec(t.position)},{"size",vec(t.size)},{"action",t.action}});for(auto&[k,v]:d.environment)env[k]=v;doc["asset"]["map_piece"]={{"entry_points",entries},{"exit_points",exits},{"connections",con},{"environment",env},{"triggers",tr}};return Result<std::string>::success(doc.dump(2));}catch(...){return Result<std::string>::failure(unread("Could not encode map piece."));}
}
Result<Def> JsonMapPieceDefinitionCodec::deserialize(std::string_view s) const {
 try{const J original=J::parse(s.begin(),s.end());if(original.at("asset").at("kind")!="map_piece")return Result<Def>::failure(unread("Not a map piece."));J doc=original;doc["asset"]["kind"]="map";auto base=JsonMapDefinitionCodec{}.deserialize(doc.dump());if(!base)return Result<Def>::failure(unread(base.error().message));auto*bm=dynamic_cast<const MapDefinition*>(base.value().get());if(!bm)throw std::runtime_error("map");MapPieceData d;d.map=bm->data();const J&p=original.at("asset").at("map_piece");d.entry_points=read_points(p.at("entry_points"));d.exit_points=read_points(p.at("exit_points"));for(auto&j:p.at("connections"))d.connections.push_back({j.at("name").get<std::string>(),j.at("exit_point").get<std::string>(),j.at("entry_point").get<std::string>()});d.environment=p.at("environment").get<std::map<std::string,std::string>>();for(auto&j:p.at("triggers"))d.triggers.push_back({j.at("name").get<std::string>(),read_vec(j.at("position")),read_vec(j.at("size")),j.at("action").get<std::string>()});auto meta=bm->metadata();meta.kind=AssetKind::map_piece;auto result=std::make_shared<MapPieceDefinition>(meta,std::move(d));if(auto v=result->validate();!v)return Result<Def>::failure(unread(v.error().message));return Result<Def>::success(std::move(result));}catch(...){return Result<Def>::failure(unread("A map piece field is missing or invalid."));}
}
} // namespace retroforge::core
