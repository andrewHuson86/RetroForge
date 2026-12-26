#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/built_in_validators.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/engine/currency.hpp>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>

using namespace retroforge;
using namespace retroforge::core;
using engine::Inventory;
using engine::Wallet;

namespace {

constexpr auto most = std::numeric_limits<std::uint64_t>::max();

AssetMetadata metadata(AssetKind kind)
{
    AssetMetadata info;
    info.id = AssetId::generate().value();
    info.kind = kind;
    info.display_name = "test";
    return info;
}

struct Money {
    AssetRegistry registry;
    AssetId small_item = item();
    AssetId big_item = item();
    std::shared_ptr<const CurrencyDefinition> coins = currency(0, true);

    AssetId item()
    {
        auto info = metadata(AssetKind::item_definition);
        ItemData data;
        data.stack_limit = 100;
        REQUIRE(registry.register_asset(std::make_shared<const ItemDefinition>(info, data)));
        return info.id;
    }

    std::shared_ptr<const CurrencyDefinition> currency(std::uint64_t limit, bool items = false)
    {
        auto info = metadata(AssetKind::currency_definition);
        if (items) {
            info.dependencies = {{small_item, "denomination.a"}, {big_item, "denomination.b"}};
        }
        auto made = std::make_shared<const CurrencyDefinition>(
            info, CurrencyData{{{"a", 1}, {"b", 25}, {"c", 100}}, limit});
        REQUIRE(made->validate());
        REQUIRE(registry.register_asset(made));
        return made;
    }
};

std::string saved(const Wallet& wallet)
{
    const auto text = wallet.serialize();
    REQUIRE(text);
    return text.value();
}

} // namespace

TEST_CASE("Currency definitions validate and serialize", "[currency]")
{
    Money money;
    const JsonCurrencyDefinitionCodec codec;
    const auto text = codec.serialize(*money.coins);
    REQUIRE(text);
    const auto read = codec.deserialize(text.value());
    REQUIRE(read);
    const auto copy = std::dynamic_pointer_cast<const CurrencyDefinition>(read.value());
    REQUIRE(copy);
    CHECK(copy->data() == money.coins->data());
    CHECK(copy->item_id("b") == money.big_item);
    CHECK_FALSE(copy->item_id("c"));
    CHECK_FALSE(codec.deserialize("{}"));
    CHECK(AssetMetadataValidator{}.validate(*money.coins).messages().empty());
    CHECK(CurrencyReferenceValidator{}.validate(money.registry).messages().empty());

    const auto invalid = [](CurrencyData data) {
        return !CurrencyDefinition{metadata(AssetKind::currency_definition), std::move(data)}
                    .validate();
    };
    CHECK(invalid({}));
    CHECK(invalid({{{"a", 2}}, 0}));
    CHECK(invalid({{{"a", 1}, {"a", 5}}, 0}));
    CHECK(invalid({{{"a", 1}, {"b", 1}}, 0}));
    CHECK(invalid({{{"a", 1}, {"b", 0}}, 0}));
    CHECK(invalid({{{" ", 1}}, 0}));
}

TEST_CASE("Currency converts between denominations", "[currency]")
{
    Money money;
    const auto converted = engine::convert_currency(*money.coins, "b", 5, "c");
    REQUIRE(converted);
    CHECK(converted.value().count == 1);
    CHECK(converted.value().remainder == 25);
    CHECK(engine::break_down_currency(*money.coins, 226).value() ==
          std::map<std::string, std::uint64_t>{{"a", 1}, {"b", 1}, {"c", 2}});
    CHECK(engine::break_down_currency(*money.coins, 0).value().empty());
    CHECK(engine::currency_amount(*money.coins, "c", most / 100));
    CHECK_FALSE(engine::currency_amount(*money.coins, "c", most / 100 + 1));
    CHECK_FALSE(engine::currency_amount(*money.coins, "z", 1));
    CHECK_FALSE(engine::convert_currency(*money.coins, "a", 1, "z"));
}

TEST_CASE("Wallet adds, removes and transfers atomically within limits", "[currency]")
{
    Money money;
    const auto id = money.coins->id();
    const auto capped = money.currency(50)->id();
    Wallet from{money.registry};
    Wallet to{money.registry};

    REQUIRE(from.add(id, 100));
    REQUIRE(from.remove(id, 30));
    CHECK(from.balance(id) == 70);
    CHECK(from.remove(id, 71).error().code == "currency.insufficient_funds");
    CHECK_FALSE(from.add(id, 0));
    CHECK_FALSE(from.remove(id, 0));
    CHECK_FALSE(from.add(AssetId::generate().value(), 1));
    CHECK_FALSE(from.add(money.small_item, 1));
    CHECK(from.add(id, most).error().code == "currency.overflow");
    CHECK_FALSE(from.add(capped, 51));
    REQUIRE(from.add(capped, 50));

    REQUIRE(to.set_limit(id, 10));
    CHECK_FALSE(from.transfer(to, id, 11));
    CHECK_FALSE(from.transfer(to, id, 71));
    CHECK_FALSE(from.transfer(from, id, 1));
    CHECK(from.balance(id) == 70);
    CHECK(to.balance(id) == 0);
    REQUIRE(from.transfer(to, id, 10));
    CHECK(from.balance(id) == 60);
    CHECK(to.balance(id) == 10);
    CHECK_FALSE(to.set_limit(id, 9));
    to.clear_limit(id);
    REQUIRE(to.add(id, most - 10));
    CHECK_FALSE(from.transfer(to, id, 1));
    CHECK(from.balance(id) == 60);
}

TEST_CASE("Wallet serializes and rejects bad documents", "[currency]")
{
    Money money;
    const auto id = money.coins->id();
    Wallet wallet{money.registry};
    REQUIRE(wallet.set_limit(id, most));
    REQUIRE(wallet.add(id, most));
    const auto text = saved(wallet);

    Wallet copy{money.registry};
    REQUIRE(copy.load(text));
    CHECK(copy.balance(id) == most);
    CHECK(saved(copy) == text);

    const auto head = std::string(R"({"format_version":1,"wallet":{"limits":)");
    for (const auto& bad :
         {std::string("not json"), head + "{}}}",
          head + R"({},"balances":{")" + id.to_string() + R"(":-1}}})",
          head + R"({},"balances":{")" + id.to_string() + R"(":0}}})",
          head + R"({},"balances":{")" + money.small_item.to_string() + R"(":1}}})",
          head + R"({")" + id.to_string() + R"(":1},"balances":{")" + id.to_string() +
              R"(":2}}})"}) {
        CHECK_FALSE(copy.load(bad));
        CHECK(saved(copy) == text);
    }
}

TEST_CASE("Currency held as items is valued and exchanged atomically", "[currency]")
{
    Money money;
    Inventory bag{money.registry};
    REQUIRE(bag.add(money.small_item, 60));
    CHECK(engine::currency_item_value(*money.coins, bag).value() == 60);

    REQUIRE(engine::exchange_currency_items(*money.coins, bag, "a", 50, "b"));
    CHECK(bag.count(money.small_item) == 10);
    CHECK(bag.count(money.big_item) == 2);
    CHECK(engine::currency_item_value(*money.coins, bag).value() == 60);

    const auto before = bag.serialize().value();
    CHECK_FALSE(engine::exchange_currency_items(*money.coins, bag, "a", 7, "b"));  // Inexact.
    CHECK_FALSE(engine::exchange_currency_items(*money.coins, bag, "a", 25, "b")); // Too few.
    CHECK_FALSE(engine::exchange_currency_items(*money.coins, bag, "b", 4, "c"));  // No item.
    engine::InventoryLimits limits;
    limits.item_limits[money.small_item] = 20;
    REQUIRE(bag.set_limits(limits));
    const auto limited = bag.serialize().value();
    CHECK_FALSE(engine::exchange_currency_items(*money.coins, bag, "b", 1, "a")); // Limit.
    CHECK(bag.serialize().value() == limited);
    CHECK(before != limited);
}
