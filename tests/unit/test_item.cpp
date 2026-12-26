#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/engine/item.hpp>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <string>

using namespace retroforge;
using namespace retroforge::core;

namespace {

AssetMetadata metadata(AssetKind kind = AssetKind::item_definition)
{
    AssetMetadata result;
    result.id = AssetId::generate().value();
    result.kind = kind;
    result.display_name = "Potion";
    result.description = "Restores health";
    return result;
}

ItemData potion()
{
    ItemData data;
    data.category = "consumables";
    data.value = 25;
    data.weight = 3;
    data.stack_limit = 10;
    data.max_quantity = 30;
    data.usable = true;
    data.consumable = true;
    data.properties = {{"cursed", false},
                       {"heal", std::int64_t{20}},
                       {"offset", std::int64_t{-4}},
                       {"scale", 2.0},
                       {"effect", std::string{"heal"}}};
    return data;
}

bool valid(const ItemData& data)
{
    return static_cast<bool>(ItemDefinition{metadata(), data}.validate());
}

} // namespace

TEST_CASE("Item definitions save and load every field", "[item]")
{
    auto info = metadata();
    info.dependencies = {{AssetId::generate().value(), "icon"},
                         {AssetId::generate().value(), "sprite"}};
    ItemData data = potion();
    data.equipment = "belt";
    data.quest_item = true;
    const ItemDefinition item{info, data};
    const JsonItemDefinitionCodec codec;

    const auto text = codec.serialize(item);
    REQUIRE(text);
    const auto loaded = codec.deserialize(text.value());
    REQUIRE(loaded);
    const auto* result = dynamic_cast<const ItemDefinition*>(loaded.value().get());
    REQUIRE(result);
    CHECK(result->metadata() == item.metadata());
    CHECK(result->data() == item.data()); // Includes each property's type.
    CHECK(result->icon_id() == info.dependencies[0].asset_id);
    CHECK(result->sprite_id() == info.dependencies[1].asset_id);

    data = potion();
    data.stack_limit = 1;
    data.max_durability = 50;
    const auto durable = codec.serialize(ItemDefinition{metadata(), data});
    REQUIRE(durable);
    const auto reloaded = codec.deserialize(durable.value());
    REQUIRE(reloaded);
    CHECK(dynamic_cast<const ItemDefinition&>(*reloaded.value()).data() == data);
}

TEST_CASE("Item codec rejects bad documents", "[item]")
{
    const JsonItemDefinitionCodec codec;
    const auto text = codec.serialize(ItemDefinition{metadata(), potion()});
    REQUIRE(text);
    const auto rejects = [&](const std::string& from, const std::string& to) {
        std::string changed = text.value();
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        return !codec.deserialize(changed);
    };
    CHECK(rejects("\"value\": 25", "\"value\": -1"));
    CHECK(rejects("\"value\": 25", "\"value\": 4294967296"));
    CHECK(rejects("\"weight\": 3", "\"weight\": 1.5"));
    CHECK(rejects("\"usable\": true", "\"usable\": 1"));
    CHECK(rejects("\"stack_limit\": 10", "\"stack_limit\": 0"));
    CHECK(rejects("\"heal\": 20", "\"heal\": null"));
    CHECK(rejects("\"heal\": 20", "\"heal\": [1]"));
    CHECK(rejects("\"heal\": 20", "\"heal\": 9223372036854775808"));
    CHECK(rejects("\"item\":", "\"other\":"));
    CHECK(rejects("\"item_definition\"", "\"tile\""));
    CHECK_FALSE(codec.deserialize("not json"));
    auto bad = potion();
    bad.category = "\xff";
    CHECK_FALSE(codec.serialize(ItemDefinition{metadata(), bad}));
}

TEST_CASE("Item definitions are validated", "[item]")
{
    const auto rejects = [](auto change) {
        ItemData data = potion();
        change(data);
        return !valid(data);
    };
    REQUIRE(valid(potion()));
    REQUIRE(valid(ItemData{}));
    CHECK(rejects([](ItemData& d) { d.category = " "; }));
    CHECK(rejects([](ItemData& d) { d.equipment = " "; }));
    CHECK(rejects([](ItemData& d) { d.stack_limit = 0; }));
    CHECK(rejects([](ItemData& d) { d.max_quantity = 9; }));
    CHECK(rejects([](ItemData& d) { d.max_durability = 5; }));
    CHECK(rejects([](ItemData& d) { d.properties[" "] = true; }));
    CHECK(rejects([](ItemData& d) {
        d.properties["x"] = std::numeric_limits<double>::infinity();
    }));

    auto two_icons = metadata();
    two_icons.dependencies = {{AssetId::generate().value(), "icon"},
                              {AssetId::generate().value(), "icon"}};
    CHECK_FALSE(ItemDefinition{two_icons, ItemData{}}.validate());
    CHECK_FALSE(ItemDefinition{metadata(AssetKind::tile), ItemData{}}.validate());

    ItemData broken;
    broken.stack_limit = 0;
    const auto report = ItemDefinitionValidator{}.validate(ItemDefinition{metadata(), broken});
    REQUIRE(report.messages().size() == 1);
    CHECK(report.messages()[0].code == "asset.item.invalid_item_stack");
}

TEST_CASE("Item definitions are looked up and references checked", "[item]")
{
    AssetRegistry registry;
    const auto tile_info = metadata(AssetKind::tile);
    const auto other = std::make_shared<const ItemDefinition>(tile_info, ItemData{});
    auto info = metadata();
    info.dependencies = {{other->id(), "icon"}};
    const auto item = std::make_shared<const ItemDefinition>(info, ItemData{});
    REQUIRE(registry.register_asset(item));
    CHECK(ItemReferenceValidator{}.validate(registry).messages().empty()); // Missing target.
    REQUIRE(registry.register_asset(other));

    const auto found = find_item_definition(registry, item->id());
    REQUIRE(found);
    CHECK(found.value() == item);
    CHECK_FALSE(find_item_definition(registry, AssetId::generate().value()));

    const auto report = ItemReferenceValidator{}.validate(registry);
    REQUIRE(report.messages().size() == 1);
    CHECK(report.messages()[0].code == "project.item.not_a_sprite");
}

TEST_CASE("Item instances have their own identity and state", "[item]")
{
    const ItemDefinition stack{metadata(), potion()};
    const auto first = engine::create_item_instance(stack, 10);
    const auto second = engine::create_item_instance(stack, 1);
    REQUIRE(first);
    REQUIRE(second);
    CHECK(first.value().instance_id != second.value().instance_id);
    CHECK(first.value().definition_id == stack.id());
    CHECK_FALSE(first.value().durability);
    CHECK_FALSE(engine::create_item_instance(stack, 0));
    CHECK_FALSE(engine::create_item_instance(stack, 11));

    ItemData data;
    data.max_durability = 50;
    const ItemDefinition sword{metadata(), data};
    auto worn = engine::create_item_instance(sword);
    const auto fresh = engine::create_item_instance(sword);
    REQUIRE(worn);
    REQUIRE(fresh);
    worn.value().durability = 0;
    CHECK(engine::validate_item_instance(worn.value(), sword));
    CHECK(fresh.value().durability == 50U);
    CHECK(sword.data().max_durability == 50U);

    auto bad = worn.value();
    bad.durability = 51;
    CHECK_FALSE(engine::validate_item_instance(bad, sword));
    bad.durability.reset();
    CHECK_FALSE(engine::validate_item_instance(bad, sword));
    CHECK_FALSE(engine::validate_item_instance(first.value(), sword));
    bad = first.value();
    bad.durability = 1;
    CHECK_FALSE(engine::validate_item_instance(bad, stack));
    bad = first.value();
    bad.instance_id = {};
    CHECK_FALSE(engine::validate_item_instance(bad, stack));
}
