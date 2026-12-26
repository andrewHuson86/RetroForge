#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/equipment_definition.hpp>

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge::core;

namespace {

AssetMetadata metadata(AssetKind kind, std::vector<AssetDependency> dependencies = {})
{
    AssetMetadata info;
    info.id = AssetId::generate().value();
    info.kind = kind;
    info.display_name = "test";
    info.dependencies = std::move(dependencies);
    return info;
}

EquipmentData sword_data()
{
    EquipmentData data;
    data.slots = {"main_hand", "off_hand"};
    data.requirements = {{"strength", 5}};
    data.modifiers = {{"agility", -1}};
    data.attack = {{"slash", 12}};
    data.protection = {{"slash", 1}};
    data.effects = {{EquipmentTrigger::equip, "sound", {{"name", std::string("draw")}}},
                    {EquipmentTrigger::unequip, "sound", {}},
                    {EquipmentTrigger::equipped, "light", {{"radius", 2.5}}}};
    return data;
}

EquipmentDefinition sword(EquipmentData data)
{
    return {metadata(AssetKind::equipment_definition,
                     {{AssetId::generate().value(), "item"},
                      {AssetId::generate().value(), "layout"}}),
            std::move(data)};
}

std::string sample(const std::string& name)
{
    std::ifstream file(std::string(RETROFORGE_SAMPLES_DIR) + "/equipment/" + name);
    REQUIRE(file);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// One equipment definition with its item, layout and appearance.
ValidationResult check(const std::string& category, const std::vector<std::string>& slots,
                       AssetKind item_kind = AssetKind::item_definition,
                       AssetKind layout_kind = AssetKind::equipment_layout,
                       AssetKind look_kind = AssetKind::sprite, int copies = 1)
{
    AssetRegistry registry;
    const auto add = [&](std::shared_ptr<const AssetDefinition> asset) {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    };
    // A wrong-kind reference is stood in for by another layout.
    const EquipmentLayoutData layout_data{{"main_hand"}, {"weapon", "relic"}};
    const auto other = [&] {
        return add(std::make_shared<const EquipmentLayout>(
            metadata(AssetKind::equipment_layout), layout_data));
    };
    ItemData item_data;
    item_data.equipment = category;
    const auto item =
        item_kind == AssetKind::item_definition
            ? add(std::make_shared<const ItemDefinition>(metadata(item_kind), item_data))
            : other();
    const auto layout =
        layout_kind == AssetKind::equipment_layout
            ? other()
            : add(std::make_shared<const ItemDefinition>(
                  metadata(AssetKind::item_definition), ItemData{}));
    // The validator reads only the appearance's kind.
    const auto look = add(std::make_shared<const EquipmentLayout>(metadata(look_kind), layout_data));
    for (int copy = 0; copy < copies; ++copy) {
        EquipmentData data;
        data.slots = slots;
        add(std::make_shared<const EquipmentDefinition>(
            metadata(AssetKind::equipment_definition,
                     {{item, "item"}, {layout, "layout"}, {look, "appearance"}}),
            data));
    }
    return EquipmentReferenceValidator{}.validate(registry);
}

bool reports(const ValidationResult& result, const std::string& code)
{
    for (const auto& entry : result.messages()) {
        if (entry.code == "project.equipment." + code) return true;
    }
    return false;
}

} // namespace

TEST_CASE("Equipment definitions and layouts serialize", "[equipment]")
{
    const JsonEquipmentDefinitionCodec codec;
    const auto original = sword(sword_data());
    const auto text = codec.serialize(original);
    REQUIRE(text);
    const auto read = codec.deserialize(text.value());
    REQUIRE(read);
    const auto copy = std::dynamic_pointer_cast<const EquipmentDefinition>(read.value());
    REQUIRE(copy);
    CHECK(copy->metadata() == original.metadata());
    CHECK(copy->data() == original.data());

    const JsonEquipmentLayoutCodec layouts;
    const EquipmentLayout layout{metadata(AssetKind::equipment_layout),
                                 {{"tail"}, {"charm"}}};
    const auto written = layouts.serialize(layout);
    REQUIRE(written);
    const auto loaded = layouts.deserialize(written.value());
    REQUIRE(loaded);
    CHECK(std::dynamic_pointer_cast<const EquipmentLayout>(loaded.value())->data() ==
          layout.data());
}

TEST_CASE("Equipment codecs reject bad documents", "[equipment]")
{
    const JsonEquipmentDefinitionCodec codec;
    const std::string good = codec.serialize(sword(sword_data())).value();
    const auto broken = [&](const std::string& from, const std::string& to) {
        std::string text = good;
        const auto at = text.find(from);
        REQUIRE(at != std::string::npos);
        text.replace(at, from.size(), to);
        return !codec.deserialize(text);
    };
    CHECK(broken("\"slots\"", "\"other\""));
    CHECK(broken("\"strength\": 5", "\"strength\": 5.5"));
    CHECK(broken("\"strength\": 5", "\"strength\": -5"));
    CHECK(broken("\"unequip\"", "\"thrown\""));
    CHECK(broken("\"effects\"", "\"other\""));
    CHECK_FALSE(codec.deserialize("not json"));
    CHECK_FALSE(JsonEquipmentLayoutCodec{}.deserialize(good));
}

TEST_CASE("Equipment slots and requirements validate", "[equipment]")
{
    const auto code = [](EquipmentData data) {
        const auto result = sword(std::move(data)).validate();
        return result ? std::string{} : result.error().code;
    };
    CHECK(code(sword_data()).empty());

    for (const auto& slots : std::vector<std::vector<std::string>>{{}, {" "}, {"a", "a"}}) {
        auto data = sword_data();
        data.slots = slots;
        CHECK(code(data) == "invalid_equipment_slot");
    }
    auto data = sword_data();
    data.requirements = {{" ", 1}};
    CHECK(code(data) == "invalid_equipment_requirement");
    data.requirements = {{"strength", -1}};
    CHECK(code(data) == "invalid_equipment_requirement");
    data = sword_data();
    data.attack = {{"", 1}};
    CHECK(code(data) == "invalid_equipment_statistic");
    data = sword_data();
    data.effects[2].parameters["radius"] = std::numeric_limits<double>::infinity();
    CHECK(code(data) == "invalid_equipment_effect");

    CHECK_FALSE(EquipmentLayout{metadata(AssetKind::equipment_layout), {{}, {"a"}}}.validate());
    CHECK_FALSE(
        EquipmentDefinition{metadata(AssetKind::equipment_definition), sword_data()}.validate());
    const EquipmentLayout empty{metadata(AssetKind::equipment_layout), {}};
    CHECK(EquipmentValidator{}.validate(empty).has_errors());
}

TEST_CASE("Invalid equipment references are detected", "[equipment]")
{
    CHECK(check("weapon", {"main_hand"}).empty());
    CHECK(check("relic", {"main_hand"}).empty()); // A game's own category.
    CHECK(reports(check("weapon", {"tail"}), "unknown_slot"));
    CHECK(reports(check("hat", {"main_hand"}), "unknown_category"));
    CHECK(reports(check("", {"main_hand"}), "unclassified_item"));
    CHECK(reports(check("weapon", {"main_hand"}, AssetKind::equipment_layout), "not_an_item"));
    CHECK(reports(check("weapon", {"main_hand"}, AssetKind::item_definition,
                        AssetKind::item_definition),
                  "not_a_layout"));
    CHECK(reports(check("weapon", {"main_hand"}, AssetKind::item_definition,
                        AssetKind::equipment_layout, AssetKind::audio),
                  "invalid_appearance"));
    CHECK(reports(check("weapon", {"main_hand"}, AssetKind::item_definition,
                        AssetKind::equipment_layout, AssetKind::sprite, 2),
                  "duplicate_item"));
    const auto unused = check("weapon", {}, AssetKind::item_definition,
                              AssetKind::equipment_layout, AssetKind::sprite, 0);
    CHECK(reports(unused, "undefined_item"));
    CHECK_FALSE(unused.has_errors());
}

TEST_CASE("Sample equipment loads and validates", "[equipment]")
{
    AssetRegistry registry;
    const auto load = [&](const IAssetDefinitionCodec& codec, const std::string& name) {
        const auto read = codec.deserialize(sample(name));
        REQUIRE(read);
        REQUIRE(registry.register_asset(read.value()));
    };
    load(JsonEquipmentLayoutCodec{}, "default.equipment_layout.json");
    load(JsonItemDefinitionCodec{}, "iron_sword.item.json");
    load(JsonEquipmentDefinitionCodec{}, "iron_sword.equipment.json");
    CHECK(EquipmentReferenceValidator{}.validate(registry).empty());
}
