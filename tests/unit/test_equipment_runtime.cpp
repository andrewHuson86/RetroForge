#include <retroforge/engine/equipment.hpp>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge::core;
using namespace retroforge::engine;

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

struct Fixture {
    AssetRegistry registry;
    AssetId layout = add(std::make_shared<const EquipmentLayout>(
        metadata(AssetKind::equipment_layout),
        EquipmentLayoutData{{"main_hand", "off_hand", "head"}, {"weapon", "armor"}}));
    AssetId sword = wearable("weapon", 8, 1, 100, {"main_hand", "off_hand"},
                             {{"strength", 5}}, 12);
    AssetId axe = wearable("weapon", 10, 1, 0, {"main_hand"}, {}, 20);
    AssetId knife = wearable("weapon", 1, 5, 0, {"off_hand"}, {}, 3);
    AssetId helmet = wearable("armor", 4, 1, 0, {"head"}, {}, 0);
    AssetId rock = add(std::make_shared<const ItemDefinition>(
        metadata(AssetKind::item_definition), ItemData{}));
    Inventory bag{registry};
    Equipment worn{registry, layout};
    EquipmentStats strong{{"strength", 5}};

    AssetId add(std::shared_ptr<const AssetDefinition> asset)
    {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }

    AssetId wearable(const std::string& category, std::uint32_t weight, std::uint32_t stack,
                     std::uint32_t durability, std::vector<std::string> slots,
                     EquipmentStats requirements, std::int64_t damage)
    {
        ItemData item;
        item.equipment = category;
        item.weight = weight;
        item.stack_limit = stack;
        item.max_durability = durability;
        const auto id = add(std::make_shared<const ItemDefinition>(
            metadata(AssetKind::item_definition), item));
        EquipmentData data;
        data.slots = std::move(slots);
        data.requirements = std::move(requirements);
        data.attack = {{"slash", damage}};
        add(std::make_shared<const EquipmentDefinition>(
            metadata(AssetKind::equipment_definition, {{id, "item"}, {layout, "layout"}}), data));
        return id;
    }

    // Adds units and returns the identity of their stack.
    AssetId give(const AssetId& item, std::uint32_t quantity = 1)
    {
        REQUIRE(bag.add(item, quantity));
        return bag.find_item(item).back().instance_id;
    }
};

template <typename Outcome>
std::string code(const Outcome& result)
{
    return result ? std::string{} : result.error().code;
}

} // namespace

TEST_CASE("Equip, unequip and swap move items and report events", "[equipment][runtime]")
{
    Fixture f;
    std::vector<EquipmentEvent> events;
    f.worn.set_listener([&](const EquipmentEvent& event) {
        // Both sides are already updated.
        CHECK((f.bag.find(event.item.instance_id) == nullptr) ==
              (event.trigger == EquipmentTrigger::equip));
        events.push_back(event);
    });
    const auto sword = f.give(f.sword);
    const auto axe = f.give(f.axe);

    REQUIRE(f.worn.equip(f.bag, sword, "main_hand", f.strong));
    CHECK(f.bag.count(f.sword) == 0);
    REQUIRE(f.worn.find("main_hand"));
    CHECK(f.worn.find("main_hand")->instance_id == sword);
    CHECK(code(f.worn.equip(f.bag, axe, "main_hand", {})) == "equipment.slot_occupied");
    CHECK(code(f.worn.swap(f.bag, axe, "off_hand", {})) == "equipment.slot_empty");

    REQUIRE(f.worn.swap(f.bag, axe, "main_hand", {}));
    CHECK(f.worn.find("main_hand")->instance_id == axe);
    CHECK(f.bag.find(sword) != nullptr);

    REQUIRE(f.worn.unequip("main_hand", f.bag));
    CHECK(f.worn.items().empty());
    CHECK(f.bag.total_quantity() == 2);
    CHECK(code(f.worn.unequip("main_hand", f.bag)) == "equipment.not_found");

    REQUIRE(events.size() == 4);
    CHECK(events[0].trigger == EquipmentTrigger::equip);
    CHECK(events[1].trigger == EquipmentTrigger::unequip);
    CHECK(events[1].item.instance_id == sword);
    CHECK(events[2].trigger == EquipmentTrigger::equip);
    CHECK(events[3].trigger == EquipmentTrigger::unequip);
    CHECK(events[3].slot == "main_hand");
}

TEST_CASE("Slots, requirements and restrictions are enforced", "[equipment][runtime]")
{
    Fixture f;
    const auto sword = f.give(f.sword);
    const auto rock = f.give(f.rock);
    const auto before = f.bag.stacks();

    CHECK(code(f.worn.equip(f.bag, sword, "tail", f.strong)) == "equipment.unknown_slot");
    CHECK(code(f.worn.equip(f.bag, sword, "head", f.strong)) == "equipment.wrong_slot");
    CHECK(code(f.worn.equip(f.bag, rock, "head", {})) == "equipment.not_equipment");
    CHECK(code(f.worn.equip(f.bag, f.layout, "head", {})) == "equipment.not_found");
    CHECK(code(f.worn.equip(f.bag, sword, "main_hand", {})) == "equipment.requirement");
    CHECK(code(f.worn.equip(f.bag, sword, "main_hand", {{"strength", 4}})) ==
          "equipment.requirement");
    REQUIRE(f.worn.set_restrictions({{}, {"weapon"}}));
    CHECK(code(f.worn.equip(f.bag, sword, "main_hand", f.strong)) == "equipment.restricted");
    REQUIRE(f.worn.set_restrictions({{"main_hand"}, {}}));
    CHECK(code(f.worn.equip(f.bag, sword, "main_hand", f.strong)) == "equipment.restricted");
    CHECK(f.bag.stacks() == before);
    CHECK(f.worn.items().empty());

    REQUIRE(f.worn.equip(f.bag, sword, "off_hand", f.strong));
    CHECK(code(f.worn.set_restrictions({{}, {"weapon"}})) == "equipment.restricted");
    CHECK(f.worn.restrictions() == EquipmentRestrictions{{"main_hand"}, {}});
}

TEST_CASE("One unit is taken from a stack and returned to it", "[equipment][runtime]")
{
    Fixture f;
    const auto knives = f.give(f.knife, 3);
    REQUIRE(f.worn.equip(f.bag, knives, "off_hand", {}));
    CHECK(f.bag.count(f.knife) == 2);
    CHECK(f.worn.find("off_hand")->quantity == 1);
    CHECK(f.worn.find("off_hand")->instance_id != knives);
    REQUIRE(f.worn.unequip("off_hand", f.bag));
    REQUIRE(f.bag.stacks().size() == 1);
    CHECK(f.bag.find(knives)->quantity == 3);
}

TEST_CASE("A failed transfer neither loses nor duplicates items", "[equipment][runtime]")
{
    Fixture f;
    const auto sword = f.give(f.sword);
    const auto axe = f.give(f.axe);
    REQUIRE(f.worn.equip(f.bag, sword, "main_hand", f.strong));
    int events = 0;
    f.worn.set_listener([&](const EquipmentEvent&) { ++events; });

    // A swap in a full inventory works, as one stack leaves and one returns.
    InventoryLimits limits;
    limits.max_stacks = 1;
    REQUIRE(f.bag.set_limits(limits));
    REQUIRE(f.worn.swap(f.bag, axe, "main_hand", {}));
    CHECK(f.bag.find(sword) != nullptr);

    // The returning axe is too heavy for the bag.
    limits.max_weight = 8;
    REQUIRE(f.bag.set_limits(limits));
    events = 0;
    const auto before = f.bag.stacks();
    CHECK(code(f.worn.swap(f.bag, sword, "main_hand", f.strong)) == "inventory.too_heavy");
    CHECK(code(f.worn.unequip("main_hand", f.bag)) == "inventory.too_many_stacks");
    CHECK(f.bag.stacks() == before);
    CHECK(f.worn.find("main_hand")->instance_id == axe);
    CHECK(events == 0);
}

TEST_CASE("Statistics, weight and durability are derived", "[equipment][runtime]")
{
    Fixture f;
    REQUIRE(f.worn.equip(f.bag, f.give(f.sword), "main_hand", f.strong));
    REQUIRE(f.worn.equip(f.bag, f.give(f.knife), "off_hand", {}));
    REQUIRE(f.worn.equip(f.bag, f.give(f.helmet), "head", {}));
    auto summary = f.worn.summary();
    REQUIRE(summary);
    CHECK(summary.value().attack.at("slash") == 15);
    CHECK(summary.value().weight == 13);

    CHECK_FALSE(f.worn.set_durability("main_hand", 101));
    CHECK_FALSE(f.worn.set_durability("head", 1));
    REQUIRE(f.worn.set_durability("main_hand", 0));
    summary = f.worn.summary();
    CHECK(summary.value().attack.at("slash") == 3);
    CHECK(summary.value().weight == 13);

    // Wear stays with the item.
    REQUIRE(f.worn.unequip("main_hand", f.bag));
    CHECK(f.bag.find_item(f.sword).at(0).durability == 0u);
    CHECK(f.worn.summary().value().weight == 5);
}

TEST_CASE("Statistic totals do not overflow", "[equipment][runtime]")
{
    Fixture f;
    const auto most = std::numeric_limits<std::int64_t>::max();
    const auto first = f.wearable("weapon", 0, 1, 0, {"main_hand"}, {}, most);
    const auto second = f.wearable("weapon", 0, 1, 0, {"off_hand"}, {}, most);
    REQUIRE(f.worn.equip(f.bag, f.give(first), "main_hand", {}));
    REQUIRE(f.worn.equip(f.bag, f.give(second), "off_hand", {}));
    CHECK(f.worn.summary().value().attack.at("slash") == most);
}
