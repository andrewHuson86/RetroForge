#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/reputation_definition.hpp>
#include <retroforge/engine/reputation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge;
using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

AssetMetadata metadata()
{
    AssetMetadata info;
    info.id = AssetId::generate().value();
    info.kind = AssetKind::reputation_definition;
    info.display_name = "Guild";
    info.description = "A test guild.";
    return info;
}

ReputationData data()
{
    return {ReputationTargetType::organization, -100, 100, 0,
            {{"unfriendly", "Unfriendly", -100, -1},
             {"neutral", "Neutral", 0, 49},
             {"friendly", "Friendly", 50, 100}}};
}

struct Recorder : IDomainNotificationSink {
    std::vector<DomainNotification> seen;
    std::function<void()> on_first;
    void publish(const DomainNotification& notification) override
    {
        seen.push_back(notification);
        if (on_first) {
            auto action = std::move(on_first);
            on_first = nullptr;
            action();
        }
    }
};

struct World {
    AssetRegistry registry;
    AssetId guild = add();
    AssetId other = add();
    AssetId hero = AssetId::generate().value();
    AssetId rival = AssetId::generate().value();

    AssetId add(const ReputationData& values = data())
    {
        const auto info = metadata();
        REQUIRE(registry.register_asset(
            std::make_shared<const ReputationDefinition>(info, values)));
        return info.id;
    }
};

} // namespace

TEST_CASE("Reputation definitions validate and serialize", "[reputation]")
{
    const ReputationDefinition definition{metadata(), data()};
    REQUIRE(definition.validate());
    CHECK(ReputationDefinitionValidator{}.validate(definition).empty());
    const JsonReputationDefinitionCodec codec;
    const auto text = codec.serialize(definition);
    REQUIRE(text);
    const auto read = codec.deserialize(text.value());
    REQUIRE(read);
    const auto copy = std::dynamic_pointer_cast<const ReputationDefinition>(read.value());
    REQUIRE(copy);
    CHECK(copy->data() == definition.data());
    CHECK(copy->metadata() == definition.metadata());
    CHECK_FALSE(codec.deserialize("{}"));
}

TEST_CASE("Malformed reputation definitions are rejected", "[reputation]")
{
    const std::vector<std::function<void(ReputationData&)>> breakages{
        [](auto& d) { d.minimum = 101; },
        [](auto& d) { d.default_value = 101; },
        [](auto& d) { d.levels.clear(); },
        [](auto& d) { d.levels[1].id = "unfriendly"; },
        [](auto& d) { d.levels[1].name = "Unfriendly"; },
        [](auto& d) { d.levels[1].id = " "; },
        [](auto& d) { d.levels[1].minimum = 1; },
        [](auto& d) { d.levels[1].minimum = -1; },
        [](auto& d) { d.levels[2].maximum = 101; },
        [](auto& d) { d.levels[2].maximum = 99; },
        [](auto& d) { std::swap(d.levels[0], d.levels[1]); }};
    for (const auto& breakage : breakages) {
        auto values = data();
        breakage(values);
        const ReputationDefinition definition{metadata(), values};
        CHECK_FALSE(definition.validate());
        CHECK(ReputationDefinitionValidator{}.validate(definition).has_errors());
        CHECK_FALSE(JsonReputationDefinitionCodec{}.serialize(definition));
    }
}

TEST_CASE("Reputation is independent, clamped and level-aware", "[reputation]")
{
    World world;
    ReputationStore store{world.registry};
    const auto at = [&] { return store.value(world.hero, world.guild).value(); };
    const auto level = [&] { return store.level(world.hero, world.guild).value(); };

    CHECK(at() == 0);
    REQUIRE(store.set(world.hero, world.guild, 49));
    CHECK(level() == "neutral");
    REQUIRE(store.increase(world.hero, world.guild, 1));
    CHECK(level() == "friendly");
    CHECK(store.value(world.rival, world.guild).value() == 0);
    CHECK(store.value(world.hero, world.other).value() == 0);
    REQUIRE(store.increase(world.hero, world.guild, std::numeric_limits<std::uint64_t>::max()));
    CHECK(at() == 100);
    REQUIRE(store.decrease(world.hero, world.guild, std::numeric_limits<std::uint64_t>::max()));
    CHECK(at() == -100);
    REQUIRE(store.set(world.hero, world.guild, 1000));
    CHECK(at() == 100);
    REQUIRE(store.reset(world.hero, world.guild));
    CHECK(at() == 0);

    auto wide = data();
    wide.minimum = std::numeric_limits<std::int64_t>::min();
    wide.maximum = std::numeric_limits<std::int64_t>::max();
    wide.levels = {{"all", "All", wide.minimum, wide.maximum}};
    const auto huge = world.add(wide);
    REQUIRE(store.decrease(world.hero, huge, std::numeric_limits<std::uint64_t>::max()));
    CHECK(store.value(world.hero, huge).value() == wide.minimum);
    REQUIRE(store.increase(world.hero, huge, std::numeric_limits<std::uint64_t>::max()));
    CHECK(store.value(world.hero, huge).value() == wide.maximum);
}

TEST_CASE("Reputation requirements and invalid references", "[reputation]")
{
    World world;
    ReputationStore store{world.registry};
    const auto met = [&](ReputationRequirement requirement) {
        return store.meets(world.hero, requirement);
    };
    CHECK(met({world.guild, 0, 0, "neutral"}).value());
    CHECK_FALSE(met({world.guild, 1, {}, {}}).value());
    CHECK_FALSE(met({world.guild, {}, -1, {}}).value());
    CHECK_FALSE(met({world.guild, {}, {}, "friendly"}).value());
    CHECK_FALSE(met({world.guild, {}, {}, {}}));
    CHECK_FALSE(met({world.guild, 1, 0, {}}));
    CHECK_FALSE(met({world.guild, {}, {}, "missing"}));
    CHECK_FALSE(met({world.hero, 0, {}, {}}));

    CHECK_FALSE(store.value(world.hero, world.rival));
    CHECK_FALSE(store.level({}, world.guild));
    CHECK_FALSE(store.set({}, world.guild, 1));
    CHECK_FALSE(store.increase(world.hero, world.rival, 1));
    CHECK_FALSE(store.decrease(world.hero, world.rival, 1));
    CHECK_FALSE(store.reset(world.hero, world.rival));
    CHECK(store.serialize().value().find("actor_id") == std::string::npos);
}

TEST_CASE("Reputation notifications", "[reputation]")
{
    World world;
    ReputationStore store{world.registry};
    Recorder sink;
    store.set_sink(&sink);

    REQUIRE(store.set(world.hero, world.guild, 0));
    REQUIRE(store.increase(world.hero, world.guild, 0));
    REQUIRE(store.reset(world.hero, world.guild));
    CHECK(sink.seen.empty());

    REQUIRE(store.set(world.hero, world.guild, 10));
    REQUIRE(sink.seen.size() == 1);
    const auto first = std::get<ReputationValueChanged>(sink.seen[0]).change;
    CHECK(first.actor_id == world.hero);
    CHECK(first.target_id == world.guild);
    CHECK(first.before == 0);
    CHECK(first.after == 10);
    CHECK(first.before_level == "neutral");
    CHECK(first.after_level == "neutral");

    REQUIRE(store.set(world.hero, world.guild, -100));
    sink.seen.clear();
    REQUIRE(store.set(world.hero, world.guild, 50));
    REQUIRE(sink.seen.size() == 4);
    CHECK(std::get<ReputationLevelChanged>(sink.seen[1]).change.after_level == "friendly");
    CHECK(std::get<ReputationThresholdCrossed>(sink.seen[2]).threshold == 0);
    CHECK(std::get<ReputationThresholdCrossed>(sink.seen[3]).threshold == 50);
    CHECK(std::get<ReputationThresholdCrossed>(sink.seen[3]).rising);

    sink.seen.clear();
    REQUIRE(store.set(world.hero, world.guild, -1));
    REQUIRE(sink.seen.size() == 4);
    CHECK(std::get<ReputationThresholdCrossed>(sink.seen[2]).level == "friendly");
    CHECK_FALSE(std::get<ReputationThresholdCrossed>(sink.seen[2]).rising);
    CHECK(std::get<ReputationThresholdCrossed>(sink.seen[3]).threshold == 0);

    // A change made by the sink is delivered after the waiting notifications.
    sink.seen.clear();
    sink.on_first = [&] { REQUIRE(store.set(world.hero, world.other, 1)); };
    REQUIRE(store.set(world.hero, world.guild, 0));
    REQUIRE(sink.seen.size() == 4);
    CHECK(std::get<ReputationValueChanged>(sink.seen[3]).change.target_id == world.other);
}

TEST_CASE("Reputation saves and restores atomically", "[reputation]")
{
    World world;
    ReputationStore store{world.registry};
    REQUIRE(store.set(world.hero, world.guild, 50));
    REQUIRE(store.set(world.rival, world.other, -1));
    const auto saved = store.serialize().value();

    ReputationStore restored{world.registry};
    Recorder sink;
    restored.set_sink(&sink);
    REQUIRE(restored.load(saved));
    CHECK(restored.level(world.hero, world.guild).value() == "friendly");
    CHECK(restored.level(world.rival, world.other).value() == "unfriendly");
    CHECK(restored.serialize().value() == saved);
    CHECK(sink.seen.empty());

    const auto entry = [&](const AssetId& target, const std::string& value) {
        return "{\"actor_id\":\"" + world.hero.to_string() + "\",\"target_id\":\"" +
               target.to_string() + "\",\"value\":" + value + "}";
    };
    const auto document = [](const std::string& entries) {
        return "{\"format_version\":1,\"reputation\":{\"values\":[" + entries + "]}}";
    };
    for (const auto& bad :
         {std::string("nonsense"), document(entry(world.guild, "101")),
          document(entry(world.guild, "1.5")), document(entry(world.rival, "1")),
          document(entry(world.guild, "18446744073709551615")),
          document(entry(world.guild, "1") + "," + entry(world.guild, "2"))}) {
        CHECK_FALSE(restored.load(bad));
        CHECK(restored.serialize().value() == saved);
    }
}
