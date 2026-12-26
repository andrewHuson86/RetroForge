#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/engine/inventory.hpp>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace retroforge;
using namespace retroforge::core;
using engine::Inventory;
using engine::InventoryEvent;
using engine::InventoryLimits;

namespace {

struct Items {
    AssetRegistry registry;
    AssetId potion = add("consumables", 2, 10, 30, 0);
    AssetId sword = add("weapons", 15, 1, 0, 50);

    AssetId add(const char* category, std::uint32_t weight, std::uint32_t stack,
                std::uint32_t most, std::uint32_t durability)
    {
        AssetMetadata info;
        info.id = AssetId::generate().value();
        info.kind = AssetKind::item_definition;
        info.display_name = category;
        ItemData data;
        data.category = category;
        data.weight = weight;
        data.stack_limit = stack;
        data.max_quantity = most;
        data.max_durability = durability;
        REQUIRE(registry.register_asset(std::make_shared<const ItemDefinition>(info, data)));
        return info.id;
    }
};

std::string saved(const Inventory& inventory)
{
    const auto text = inventory.serialize();
    REQUIRE(text);
    return text.value();
}

std::vector<std::uint32_t> quantities(const Inventory& inventory)
{
    std::vector<std::uint32_t> result;
    for (const auto& stack : inventory.stacks()) result.push_back(stack.quantity);
    return result;
}

using Sizes = std::vector<std::uint32_t>;

} // namespace

TEST_CASE("Inventory adds, finds, counts and removes items", "[inventory]")
{
    Items items;
    Inventory bag{items.registry};
    REQUIRE(bag.add(items.potion, 7));
    REQUIRE(bag.add(items.potion, 18));
    CHECK(quantities(bag) == Sizes{10, 10, 5});
    CHECK(bag.count(items.potion) == 25);
    CHECK(bag.find_item(items.potion).size() == 3);
    CHECK(bag.total_quantity() == 25);
    CHECK(bag.total_weight().value() == 50);

    const auto first = bag.stacks().front().instance_id;
    REQUIRE(bag.find(first));
    CHECK(bag.find(first)->quantity == 10);
    CHECK_FALSE(bag.find(AssetId::generate().value()));

    const auto before = saved(bag);
    CHECK_FALSE(bag.add(items.potion, 6)); // Definition maximum of 30.
    CHECK_FALSE(bag.add(items.potion, 0));
    CHECK_FALSE(bag.add(AssetId::generate().value(), 1));
    CHECK_FALSE(bag.add(bag.stacks().front())); // Same identity twice.
    CHECK_FALSE(bag.remove(first, 11));
    CHECK_FALSE(bag.remove(first, 0));
    CHECK_FALSE(bag.remove_item(items.potion, 26));
    CHECK(saved(bag) == before);

    REQUIRE(bag.remove_item(items.potion, 7));
    CHECK(quantities(bag) == Sizes{10, 8});
    REQUIRE(bag.remove(first, 10));
    CHECK_FALSE(bag.find(first));
    CHECK(quantities(bag) == Sizes{8});

    // A huge request fails without building the stacks.
    CHECK_FALSE(bag.add(items.sword, std::numeric_limits<std::uint32_t>::max()));
    CHECK(quantities(bag) == Sizes{8});
}

TEST_CASE("Inventory limits restrict contents and can change", "[inventory]")
{
    Items items;
    Inventory bag{items.registry};
    REQUIRE(bag.add(items.potion, 10));
    const auto rejects = [&](const InventoryLimits& limits, const AssetId& id,
                             std::uint32_t quantity, const char* code) {
        REQUIRE(bag.set_limits(limits));
        const auto before = saved(bag);
        const auto result = bag.add(id, quantity);
        REQUIRE_FALSE(result);
        CHECK(result.error().code == code);
        CHECK(saved(bag) == before);
    };
    InventoryLimits limits;
    limits.max_stacks = 1;
    rejects(limits, items.potion, 1, "inventory.too_many_stacks");
    limits = {};
    limits.max_quantity = 12;
    rejects(limits, items.potion, 3, "inventory.too_many_items");
    CHECK(bag.add(items.potion, 2));
    limits = {};
    limits.max_weight = 39; // 24 held; a sword weighs 15.
    REQUIRE(bag.set_limits(limits));
    CHECK(bag.add(items.sword, 1));
    CHECK(bag.total_weight().value() == 39);
    rejects(limits, items.potion, 1, "inventory.too_heavy");
    limits = {};
    limits.categories = {"consumables", "weapons"};
    REQUIRE(bag.set_limits(limits));
    limits.categories = {"consumables"}; // A sword is held.
    CHECK_FALSE(bag.set_limits(limits));
    CHECK(bag.limits().categories.size() == 2);
    REQUIRE(bag.remove_item(items.sword, 1));
    rejects(limits, items.sword, 1, "inventory.category");
    limits = {};
    limits.item_limits[items.sword] = 0;
    rejects(limits, items.sword, 1, "inventory.item_limit");
    limits = {};
    limits.item_limits[items.potion] = 13;
    rejects(limits, items.potion, 2, "inventory.item_limit");
    limits.item_limits[items.potion] = 11; // 12 held.
    CHECK_FALSE(bag.set_limits(limits));
    CHECK(bag.set_limits({}));
}

TEST_CASE("Inventory splits and merges stacks", "[inventory]")
{
    Items items;
    Inventory bag{items.registry};
    REQUIRE(bag.add(items.potion, 8));
    const auto first = bag.stacks().front().instance_id;
    CHECK_FALSE(bag.split(first, 0));
    CHECK_FALSE(bag.split(first, 8));
    const auto part = bag.split(first, 5);
    REQUIRE(part);
    CHECK(part.value() != first);
    CHECK(quantities(bag) == Sizes{3, 5});

    REQUIRE(bag.add(items.potion, 12)); // Fills both: 10, 10.
    CHECK_FALSE(bag.merge(first, part.value())); // Target full.
    REQUIRE(bag.remove(part.value(), 4));
    const auto moved = bag.merge(first, part.value());
    REQUIRE(moved);
    CHECK(moved.value() == 4); // Partial merge.
    CHECK(quantities(bag) == Sizes{6, 10});
    CHECK_FALSE(bag.merge(first, first));

    REQUIRE(bag.add(items.sword, 1));
    CHECK_FALSE(bag.merge(first, bag.stacks().back().instance_id));
}

TEST_CASE("Inventory transfers are atomic", "[inventory]")
{
    Items items;
    Inventory from{items.registry};
    Inventory to{items.registry};
    auto sword = engine::create_item_instance(
        *find_item_definition(items.registry, items.sword).value()).value();
    sword.durability = 7;
    REQUIRE(from.add(sword));
    REQUIRE(from.add(items.potion, 10));
    const auto potions = from.stacks().back().instance_id;
    REQUIRE(to.add(items.potion, 8));

    InventoryLimits limits;
    limits.max_weight = 20;
    REQUIRE(to.set_limits(limits));
    const auto from_before = saved(from);
    const auto to_before = saved(to);
    CHECK_FALSE(from.transfer(to, sword.instance_id));
    CHECK_FALSE(from.transfer(to, potions));
    CHECK_FALSE(from.transfer_quantity(to, potions, 3));
    CHECK_FALSE(from.transfer_quantity(to, potions, 11));
    CHECK_FALSE(from.transfer(from, potions));
    CHECK_FALSE(from.transfer_quantity(from, potions, 1));
    CHECK(saved(from) == from_before);
    CHECK(saved(to) == to_before);
    REQUIRE(to.set_limits({}));

    REQUIRE(from.transfer_quantity(to, potions, 5)); // Partial: fills, then adds.
    CHECK(from.count(items.potion) == 5);
    CHECK(quantities(to) == Sizes{10, 3});
    REQUIRE(from.transfer_quantity(to, potions, 5));
    CHECK_FALSE(from.find(potions));
    CHECK(quantities(to) == Sizes{10, 8});

    REQUIRE(from.transfer(to, sword.instance_id));
    CHECK(from.stacks().empty());
    REQUIRE(to.find(sword.instance_id));
    CHECK(*to.find(sword.instance_id) == sword);
    REQUIRE(to.transfer_quantity(from, sword.instance_id, 1));
    REQUIRE(from.find(sword.instance_id));
    CHECK(*from.find(sword.instance_id) == sword);
}

TEST_CASE("Inventory reports successful changes only", "[inventory]")
{
    Items items;
    Inventory from{items.registry};
    Inventory to{items.registry};
    std::vector<InventoryEvent> events;
    from.set_listener([&](const InventoryEvent& event) { events.push_back(event); });

    REQUIRE(from.add(items.potion, 4));
    REQUIRE(events.size() == 1);
    REQUIRE(events[0].changes.size() == 1);
    CHECK_FALSE(events[0].changes[0].before);
    CHECK(events[0].changes[0].after->quantity == 4);
    const auto id = events[0].changes[0].after->instance_id;

    CHECK_FALSE(from.add(items.potion, 100));
    REQUIRE(from.set_limits({})); // Nothing changes.
    CHECK(events.size() == 1);

    bool both_committed = false;
    from.set_listener([&](const InventoryEvent& event) {
        events.push_back(event);
        both_committed = to.count(items.potion) == 4;
    });
    std::size_t received = 0;
    to.set_listener([&](const InventoryEvent&) { ++received; });
    REQUIRE(from.transfer(to, id));
    REQUIRE(events.size() == 2);
    CHECK(events[1].changes[0].before->instance_id == id);
    CHECK_FALSE(events[1].changes[0].after);
    CHECK(both_committed);
    CHECK(received == 1);

    InventoryLimits limits;
    limits.max_stacks = 3;
    REQUIRE(from.set_limits(limits));
    REQUIRE(events.size() == 3);
    CHECK(events[2].limits_changed);
}

TEST_CASE("Inventory refuses to exchange an item for itself", "[inventory]")
{
    Items items;
    Inventory bag{items.registry};
    auto sword = engine::create_item_instance(
        *find_item_definition(items.registry, items.sword).value()).value();
    sword.durability = 7;
    REQUIRE(bag.add(sword));

    const auto result = bag.exchange(items.sword, 1, items.sword, 1);
    REQUIRE_FALSE(result);
    CHECK(result.error().code == "inventory.same_item");
    REQUIRE(bag.find(sword.instance_id));
    CHECK(*bag.find(sword.instance_id) == sword);
}

TEST_CASE("Inventories serialize", "[inventory]")
{
    Items items;
    Inventory bag{items.registry};
    InventoryLimits limits;
    limits.max_stacks = 5;
    limits.max_quantity = 100;
    limits.max_weight = std::numeric_limits<std::uint64_t>::max();
    limits.categories = {"consumables", "weapons"};
    limits.item_limits[items.potion] = 20;
    REQUIRE(bag.set_limits(limits));
    REQUIRE(bag.add(items.potion, 12));
    auto sword = engine::create_item_instance(
        *find_item_definition(items.registry, items.sword).value()).value();
    sword.durability = 0;
    REQUIRE(bag.add(sword));
    const auto text = saved(bag);

    Inventory loaded{items.registry};
    REQUIRE(loaded.load(text));
    CHECK(loaded.limits() == limits);
    CHECK(loaded.stacks() == bag.stacks());

    const auto rejects = [&](const std::string& from, const std::string& to) {
        std::string changed = text;
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        return !loaded.load(changed);
    };
    CHECK(rejects("\"format_version\": 1", "\"format_version\": 2"));
    CHECK(rejects("\"quantity\": 10", "\"quantity\": 11"));  // Stack limit.
    CHECK(rejects("\"quantity\": 10", "\"quantity\": -1"));
    CHECK(rejects("\"durability\": 0", "\"durability\": 51"));
    CHECK(rejects("\"max_stacks\": 5", "\"max_stacks\": 1")); // Contents exceed it.
    CHECK(rejects("\"max_stacks\": 5", "\"max_stacks\": null"));
    CHECK(rejects("\"categories\"", "\"other\""));
    CHECK(rejects(items.sword.to_string(), AssetId::generate().value().to_string()));
    CHECK_FALSE(loaded.load("not json"));
    CHECK_FALSE(loaded.load("[]"));
    CHECK(loaded.stacks() == bag.stacks()); // Failed loads change nothing.
    CHECK(loaded.limits() == limits);
}
