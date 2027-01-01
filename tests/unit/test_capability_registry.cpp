// Checks docs/ai/capabilities.json against the codecs and sources it describes.
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/core/character_definition.hpp>
#include <retroforge/core/container_definition.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/dialogue_definition.hpp>
#include <retroforge/core/effect_definition.hpp>
#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/core/event_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/map_definition.hpp>
#include <retroforge/core/map_piece_definition.hpp>
#include <retroforge/core/music_definition.hpp>
#include <retroforge/core/progression_definition.hpp>
#include <retroforge/core/quest_definition.hpp>
#include <retroforge/core/recipe_definition.hpp>
#include <retroforge/core/reputation_definition.hpp>
#include <retroforge/core/sequence_definition.hpp>
#include <retroforge/core/skill_definition.hpp>
#include <retroforge/core/spell_definition.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/core/synth_definition.hpp>
#include <retroforge/core/texture_definition.hpp>
#include <retroforge/core/tile_definition.hpp>
#include <retroforge/core/version.hpp>

namespace {
using namespace retroforge::core;
using Json = nlohmann::json;
namespace fs = std::filesystem;

const fs::path source_root{RETROFORGE_SOURCE_DIR};

std::string read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

Json registry() { return Json::parse(read(source_root / "docs/ai/capabilities.json")); }

template <typename Codec>
std::unique_ptr<IAssetDefinitionCodec> make() { return std::make_unique<Codec>(); }

std::unique_ptr<IAssetDefinitionCodec> codec(const std::string& name, const std::string& kind) {
    if (name == "JsonAssetDefinitionCodec") {
        const std::map<std::string, AssetKind> envelope_only{
            {"entity_definition", AssetKind::entity_definition},
            {"audio", AssetKind::audio}};
        const auto found = envelope_only.find(kind);
        if (found == envelope_only.end()) return nullptr;
        return std::make_unique<JsonAssetDefinitionCodec>(found->second);
    }
#define CODEC(type) {#type, &make<type>}
    const std::map<std::string, std::unique_ptr<IAssetDefinitionCodec> (*)()> typed{
        CODEC(JsonTextureDefinitionCodec), CODEC(JsonSpriteDefinitionCodec), CODEC(JsonAnimationDefinitionCodec),
        CODEC(JsonTileDefinitionCodec), CODEC(JsonMapDefinitionCodec),
        CODEC(JsonMapPieceDefinitionCodec), CODEC(JsonItemDefinitionCodec),
        CODEC(JsonCurrencyDefinitionCodec), CODEC(JsonEquipmentLayoutCodec),
        CODEC(JsonEquipmentDefinitionCodec), CODEC(JsonCharacterDefinitionCodec),
        CODEC(JsonContainerDefinitionCodec), CODEC(JsonReputationDefinitionCodec),
        CODEC(JsonQuestDefinitionCodec), CODEC(JsonEventDefinitionCodec),
        CODEC(JsonTriggerDefinitionCodec), CODEC(JsonProgressionDefinitionCodec),
        CODEC(JsonAbilityDefinitionCodec), CODEC(JsonSkillTreeDefinitionCodec),
        CODEC(JsonEffectDefinitionCodec), CODEC(JsonSpellDefinitionCodec),
        CODEC(JsonRecipeDefinitionCodec), CODEC(JsonDialogueDefinitionCodec),
        CODEC(JsonSequenceDefinitionCodec), CODEC(JsonInstrumentDefinitionCodec),
        CODEC(JsonSoundEffectDefinitionCodec), CODEC(JsonMusicDefinitionCodec)};
#undef CODEC
    const auto found = typed.find(name);
    return found == typed.end() ? nullptr : found->second();
}

bool has_type(const Json& value, const std::string& type) {
    if (type == "boolean") return value.is_boolean();
    if (type == "integer") return value.is_number_integer();
    if (type == "number") return value.is_number();
    if (type == "string") return value.is_string();
    if (type == "array") return value.is_array();
    if (type == "object") return value.is_object();
    return false;
}

// Every contradiction found, so a failure names all of them.
std::vector<std::string> problems(const Json& root) {
    std::vector<std::string> found;
    std::set<std::string> ids;
    const auto formats = read(source_root / "docs/DATA_FORMATS.md");
    const auto& levels = root.at("maturity_levels");

    for (const auto& entry : root.at("asset_kinds")) {
        const std::string id = entry.at("id");
        const auto report = [&](const std::string& text) { found.push_back(id + ": " + text); };

        if (!ids.insert(id).second) report("listed twice");
        const std::string maturity = entry.at("maturity");
        if (!levels.contains(maturity)) report("unknown maturity " + maturity);
        if (maturity == "partial" && !entry.contains("limitations")) {
            report("partial without limitations");
        }
        if (formats.find("# " + entry.at("documentation").get<std::string>()) ==
            std::string::npos) {
            report("no such DATA_FORMATS.md heading");
        }
        const auto decoder = codec(entry.at("codec"), id);
        if (!decoder) {
            report("unknown codec");
            continue;
        }

        const Json& example = entry.at("example");
        const Json& asset = example.at("asset");
        const auto decoded = decoder->deserialize(example.dump());
        if (!decoded) {
            report("example rejected: " + decoded.error().message);
            continue;
        }
        if (asset.at("kind") != id) report("example has another kind");

        std::set<std::string> listed_members;
        for (const auto& [member, fields] : entry.at("payloads").items()) {
            listed_members.insert(member);
            if (!asset.contains(member)) {
                report("example lacks payload " + member);
                continue;
            }
            std::set<std::string> listed;
            for (const auto& field : fields) {
                const std::string name = field.at("name");
                listed.insert(name);
                if (!asset.at(member).contains(name)) {
                    report("example lacks field " + name);
                    continue;
                }
                if (!has_type(asset.at(member).at(name), field.at("type"))) {
                    report("wrong type for " + name);
                }
                Json without = example;
                without["asset"][member].erase(name);
                const auto omitted = decoder->deserialize(without.dump());
                const bool required = !omitted;
                if (omitted) {
                    // The listed default is what the codec writes for an omitted field.
                    const auto rewritten = decoder->serialize(*omitted.value());
                    const Json payload =
                        rewritten ? Json::parse(rewritten.value()).at("asset").at(member)
                                  : Json::object();
                    const Json actual = payload.contains(name) ? payload.at(name) : Json();
                    const Json stated = field.contains("default") ? field.at("default") : Json();
                    if (actual != stated) {
                        report("wrong default for " + name + ", codec writes " + actual.dump());
                    }
                }
                if (required && field.contains("default")) report("default on required " + name);
                if (required != field.at("required").get<bool>()) {
                    report("wrong required flag for " + name);
                }
            }
            // Fields the codec writes must all be listed.
            const auto written = decoder->serialize(*decoded.value());
            if (!written) {
                report("example cannot be written");
                continue;
            }
            const Json document = Json::parse(written.value());
            for (const auto& [name, value] : document.at("asset").at(member).items()) {
                if (!listed.contains(name)) report("unlisted field " + name);
            }
        }
        for (const auto& [name, value] : asset.items()) {
            const bool common = name == "id" || name == "kind" || name == "schema_version" ||
                                name == "display_name" || name == "description" ||
                                name == "dependencies";
            if (!common && !listed_members.contains(name)) report("unlisted payload " + name);
        }

        std::set<std::string> roles;
        for (const auto& role : entry.at("dependency_roles")) {
            roles.insert(role.at("role").get<std::string>());
            if (!role.at("max").is_null() && role.at("min") > role.at("max")) {
                report("role minimum above maximum");
            }
        }
        for (const auto& dependency : asset.at("dependencies")) {
            if (!roles.contains(dependency.at("role"))) report("example uses an unlisted role");
        }

        std::string sources;
        for (const auto& path : entry.at("sources")) {
            const auto text = read(source_root / path.get<std::string>());
            if (text.empty()) report("missing source " + path.get<std::string>());
            sources += text;
        }
        for (const auto& value : entry.at("diagnostic_codes")) {
            const std::string code = value;
            const std::string last = code.substr(code.rfind('.') + 1);
            if (sources.find(code) == std::string::npos &&
                sources.find('"' + last + '"') == std::string::npos) {
                report("diagnostic not in sources: " + code);
            }
        }
    }

    for (const auto& entry : root.at("asset_kinds")) {
        for (const auto& role : entry.at("dependency_roles")) {
            for (const auto& target : role.at("target_kinds")) {
                if (!ids.contains(target)) found.push_back("unknown role target kind");
            }
        }
    }
    for (const auto& feature : root.at("features")) {
        if (!levels.contains(feature.at("maturity").get<std::string>())) {
            found.push_back("feature with unknown maturity");
        }
    }
    return found;
}

std::set<std::string> matches(const std::string& text, const std::regex& pattern) {
    std::set<std::string> result;
    for (std::sregex_iterator it(text.begin(), text.end(), pattern), end; it != end; ++it) {
        result.insert((*it)[1].str());
    }
    return result;
}

std::string all_text(const fs::path& directory) {
    std::string text;
    for (const auto& file : fs::directory_iterator(directory)) text += read(file.path());
    return text;
}

} // namespace

TEST_CASE("The capability registry agrees with the codecs", "[capabilities]") {
    const auto root = registry();
    CHECK(root.at("format") == "retroforge.capabilities");
    CHECK(root.at("format_version") == 1);
    CHECK(root.at("engine_version") == std::string(version()));
    CHECK(problems(root) == std::vector<std::string>{});
}

TEST_CASE("The capability registry covers every asset kind", "[capabilities]") {
    const auto enums = read(source_root / "shared/core/include/retroforge/core/enums.hpp");
    const auto body = matches(enums, std::regex(R"(enum class AssetKind[^{]*\{([^}]*)\})"));
    REQUIRE(body.size() == 1);
    auto expected = matches(*body.begin(), std::regex(R"(([a-z_]+))"));
    REQUIRE(expected.erase("unknown") == 1);

    std::set<std::string> listed;
    const auto root = registry();
    for (const auto& entry : root.at("asset_kinds")) listed.insert(entry.at("id"));
    CHECK(listed == expected);
}

TEST_CASE("The capability registry lists every validator, role and project code",
          "[capabilities]") {
    const auto headers = all_text(source_root / "shared/core/include/retroforge/core");
    const auto sources = all_text(source_root / "shared/core/src");
    const auto root = registry();

    std::set<std::string> validators;
    std::set<std::string> roles;
    std::set<std::string> codes;
    for (const auto& code : root.at("common_diagnostic_codes")) codes.insert(code);
    for (const auto& entry : root.at("asset_kinds")) {
        for (const auto& name : entry.at("validators")) validators.insert(name);
        for (const auto& role : entry.at("dependency_roles")) {
            const std::string name = role.at("role");
            roles.insert(name.substr(0, name.find('<')));
        }
        for (const auto& code : entry.at("diagnostic_codes")) codes.insert(code);
    }

    CHECK(validators ==
          matches(headers,
                  std::regex(R"(class (\w+) final : public I(?:Object|Project)Validator)")));
    CHECK(roles == matches(headers,
                           std::regex(R"re(_(?:role|prefix)(?:_prefix)?\s*=\s*"([a-z_.]+)")re")));
    for (const auto& code :
         matches(sources, std::regex(R"re("((?:project|asset)\.[a-z_]+\.[a-z_.]*[a-z_])")re"))) {
        INFO(code);
        CHECK(codes.contains(code));
    }
}

TEST_CASE("Contradictory capability entries are detected", "[capabilities]") {
    const auto valid = registry();
    const auto broken = [&](const auto& change) {
        Json copy = valid;
        change(copy["asset_kinds"]);
        return !problems(copy).empty();
    };
    const auto sprite = [](Json& kinds) -> Json& {
        for (auto& entry : kinds) {
            if (entry["id"] == "sprite") return entry;
        }
        throw std::runtime_error("no sprite entry");
    };

    CHECK(broken([](Json& kinds) { kinds.push_back(kinds[0]); }));
    CHECK(broken([&](Json& k) { sprite(k)["maturity"] = "finished"; }));
    CHECK(broken([&](Json& k) { sprite(k)["codec"] = "NoSuchCodec"; }));
    CHECK(broken([&](Json& k) { sprite(k)["payloads"]["sprite"][0]["required"] = false; }));
    CHECK(broken([&](Json& k) { sprite(k)["payloads"]["sprite"][0]["type"] = "string"; }));
    CHECK(broken([&](Json& k) { sprite(k)["payloads"]["sprite"].erase(0); }));
    CHECK(broken([&](Json& k) { sprite(k)["dependency_roles"] = Json::array(); }));
    CHECK(broken([&](Json& k) {
        sprite(k)["diagnostic_codes"].push_back("asset.sprite.no_such_code");
    }));
    CHECK_THROWS(broken([&](Json& k) { sprite(k).erase("maturity"); }));
}
