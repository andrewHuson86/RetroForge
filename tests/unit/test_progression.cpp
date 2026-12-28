// Phase 14.7: character experience and level progression.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/progression.hpp>
#include <retroforge/engine/trigger_system.hpp>

#include <limits>

using namespace retroforge;
using core::AssetId;
using core::AssetKind;
using C = core::TriggerCategory;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId curve = make_id(1);
const AssetId endless = make_id(2);
const AssetId sword = make_id(3);
const AssetId hero = make_id(200);
const AssetId companion = make_id(201);

core::AssetMetadata metadata(AssetId id, AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

core::LevelReward reward(const char* id, std::uint32_t level, const char* type,
                         std::int64_t amount, AssetId target = {}, const char* key = "") {
    return {id, level, type, target, key, amount};
}

core::ProgressionData levels() {
    core::ProgressionData data;
    data.thresholds = {100, 250, 500};
    data.awards = {{"defeat.wolf", 40}};
    data.rewards = {reward("points3", 3, "skill_points", 2),
                    reward("points2", 2, "skill_points", 1),
                    reward("dash", 4, "ability", 1, {}, "dash")};
    return data;
}

struct Context final : engine::IEventContext {
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return false; }
    std::optional<core::EventValue> game_variable(const AssetId&,
                                                  const std::string&) const override {
        return std::nullopt;
    }
};

struct Recorder final : engine::IDomainNotificationSink {
    std::vector<engine::DomainNotification> seen;
    void publish(const engine::DomainNotification& notification) override {
        seen.push_back(notification);
    }
};

core::AssetRegistry& add(core::AssetRegistry& registry,
                         std::shared_ptr<core::AssetDefinition> asset) {
    REQUIRE(registry.register_asset(std::move(asset)));
    return registry;
}

struct Project {
    core::AssetRegistry registry;
    Project() {
        add(registry, std::make_shared<core::ProgressionDefinition>(
                          metadata(curve, AssetKind::progression_definition), levels()));
        auto keep = levels();
        keep.overflow = core::ProgressionOverflow::keep;
        keep.rewards.clear();
        add(registry, std::make_shared<core::ProgressionDefinition>(
                          metadata(endless, AssetKind::progression_definition), keep));
    }
};

} // namespace

TEST_CASE("Characters progress independently across thresholds", "[progression]") {
    Project project;
    engine::ProgressionStore store(project.registry);
    REQUIRE(store.add(hero, curve));
    REQUIRE(store.add(companion, curve));
    REQUIRE(store.award(hero, 99));
    CHECK(store.level(hero).value() == 1);
    REQUIRE(store.award(hero, 1));
    CHECK(store.level(hero).value() == 2);
    CHECK(store.find(hero)->skill_points == 1);
    REQUIRE(store.award_rule(companion, "defeat.wolf"));
    CHECK(store.find(companion)->experience == 40);
    CHECK(store.find(hero)->experience == 100);
    CHECK(store.level(companion).value() == 1);
}

TEST_CASE("Several levels publish ordered notifications and grant once", "[progression]") {
    Project project;
    engine::ProgressionStore store(project.registry);
    Recorder sink;
    store.set_sink(&sink);
    REQUIRE(store.add(hero, curve));
    REQUIRE(store.award(hero, 300, "combat"));
    REQUIRE(sink.seen.size() == 4);
    const auto& gained = std::get<engine::ExperienceGained>(sink.seen[0]);
    CHECK(gained.before == 0);
    CHECK(gained.after == 300);
    CHECK(gained.source == "combat");
    CHECK(std::get<engine::LevelChanged>(sink.seen[1]).after == 3);
    CHECK(std::get<engine::ProgressionRewardGranted>(sink.seen[2]).reward.id == "points2");
    CHECK(std::get<engine::ProgressionRewardGranted>(sink.seen[3]).reward.id == "points3");
    const auto& second = std::get<engine::ProgressionRewardGranted>(sink.seen[3]);
    CHECK(second.change.before == 1);
    CHECK(second.change.after == 3);
    REQUIRE(store.claim_rewards(hero));
    CHECK(sink.seen.size() == 4);
    CHECK(store.find(hero)->skill_points == 3);
}

TEST_CASE("Maximum level discards or keeps overflow", "[progression]") {
    Project project;
    engine::ProgressionStore store(project.registry);
    REQUIRE(store.add(hero, curve));
    REQUIRE(store.add(companion, endless));
    constexpr auto most = std::numeric_limits<std::int64_t>::max();
    static_cast<void>(store.award(hero, most));
    REQUIRE(store.award(companion, most));
    REQUIRE(store.award(companion, most));
    CHECK(store.find(hero)->experience == 500);
    CHECK(store.find(companion)->experience == most);
    CHECK(store.level(hero).value() == 4);
    CHECK(store.level(companion).value() == 4);
    Recorder sink;
    store.set_sink(&sink);
    REQUIRE(store.award(hero, 5));
    CHECK(sink.seen.empty());
}

TEST_CASE("Failed rewards are retried and survive a restore", "[progression]") {
    Project project;
    engine::ProgressionStore store(project.registry);
    REQUIRE(store.add(hero, curve));
    const auto delivery = make_id(90);
    REQUIRE(store.award(hero, 500, "quest", delivery));
    CHECK_FALSE(store.find(hero)->claimed_rewards.contains("dash"));
    CHECK(store.claim_rewards(hero).error().code == "progression.no_handler");
    const auto saved = store.serialize();
    REQUIRE(saved);

    engine::ProgressionStore restored(project.registry);
    Recorder sink;
    restored.set_sink(&sink);
    int granted = 0;
    restored.set_reward_handler("ability", [&](const AssetId& id, const core::LevelReward&) {
        ++granted;
        // Calling back must not grant the same reward again.
        CHECK(restored.claim_rewards(id));
        CHECK_FALSE(restored.load(saved.value()));
        return core::Result<engine::RewardChange>::success({0, 1});
    });
    REQUIRE(restored.load(saved.value()));
    CHECK(sink.seen.empty());
    REQUIRE(restored.award(hero, 500, "quest", delivery)); // Already counted.
    CHECK(sink.seen.empty());
    REQUIRE(restored.claim_rewards(hero));
    REQUIRE(restored.claim_rewards(hero));
    CHECK(granted == 1);
    CHECK(sink.seen.size() == 1);
    CHECK(restored.find(hero)->skill_points == 3);
}

TEST_CASE("Invalid progression data and awards are refused", "[progression]") {
    Project project;
    const auto valid = [](const core::ProgressionData& data) {
        return static_cast<bool>(
            core::ProgressionDefinition(metadata(curve, AssetKind::progression_definition), data)
                .validate());
    };
    CHECK(valid(levels()));
    for (const auto& thresholds :
         {std::vector<std::int64_t>{}, {0}, {100, 100}, {100, 50}}) {
        auto data = levels();
        data.rewards.clear();
        data.thresholds = thresholds;
        CHECK_FALSE(valid(data));
    }
    auto data = levels();
    data.awards["bad"] = 0;
    CHECK_FALSE(valid(data));
    for (const auto& bad :
         {reward("a", 1, "skill_points", 1), reward("a", 5, "skill_points", 1),
          reward("a", 2, "skill_points", 0), reward("a", 2, "item", 1),
          reward("points2", 2, "skill_points", 1), reward("a", 2, "statistic", 1)}) {
        data = levels();
        data.rewards.push_back(bad);
        CHECK_FALSE(valid(data));
    }

    data = levels();
    data.rewards = {reward("gift", 2, "item", 1, sword)};
    CHECK_FALSE(core::check_progression_references(data, project.registry));
    add(project.registry, std::make_shared<core::ProgressionDefinition>(
                              metadata(make_id(4), AssetKind::progression_definition), data));
    CHECK_FALSE(
        core::ProgressionReferenceValidator{}.validate(project.registry).messages().empty());

    engine::ProgressionStore store(project.registry);
    CHECK_FALSE(store.add({}, curve));
    CHECK_FALSE(store.add(hero, make_id(4)));
    CHECK_FALSE(store.add(hero, make_id(99)));
    CHECK_FALSE(store.award(hero, 1));
    REQUIRE(store.add(hero, curve));
    CHECK_FALSE(store.add(hero, curve));
    CHECK_FALSE(store.award(hero, 0));
    CHECK_FALSE(store.award(hero, -5));
    CHECK_FALSE(store.award_rule(hero, "missing"));
    CHECK(store.find(hero)->experience == 0);
    CHECK_FALSE(store.load("{}"));
    CHECK_FALSE(store.load("not json"));
    CHECK(store.find(hero) != nullptr);
}

TEST_CASE("Progression definitions round trip through JSON", "[progression]") {
    const core::ProgressionDefinition definition(
        metadata(curve, AssetKind::progression_definition), levels());
    const core::JsonProgressionDefinitionCodec codec;
    const auto written = codec.serialize(definition);
    REQUIRE(written);
    const auto read = codec.deserialize(written.value());
    REQUIRE(read);
    CHECK(dynamic_cast<const core::ProgressionDefinition&>(*read.value()).data() == levels());
}

TEST_CASE("Quests, events and triggers use progression", "[progression]") {
    Project project;
    core::QuestData quest;
    core::QuestStep step;
    step.id = "talk";
    core::QuestObjective objective;
    objective.id = "hello";
    objective.key = "hello";
    step.objectives = {objective};
    quest.steps = {step};
    quest.rewards = {{"xp", "experience", {}, {}, 100}};
    add(project.registry, std::make_shared<core::QuestDefinition>(
                              metadata(make_id(10), AssetKind::quest_definition), quest));

    core::EventData data;
    core::EventAction action;
    action.id = "bonus";
    action.type = "experience.award";
    action.parameters = {{"rule", core::literal(std::string("defeat.wolf"))}};
    data.actions = {action};
    add(project.registry, std::make_shared<core::EventDefinition>(
                              metadata(make_id(11), AssetKind::event_definition), data));
    core::TriggerData trigger;
    trigger.category = C::level_changed;
    trigger.event = {core::DefinitionScope::asset, make_id(11)};
    trigger.match = {{"after", core::literal(std::int64_t{2})}};
    add(project.registry, std::make_shared<core::TriggerDefinition>(
                              metadata(make_id(12), AssetKind::trigger_definition), trigger));

    Context context;
    engine::ReputationStore reputation(project.registry);
    engine::QuestLog quests(project.registry, context, reputation);
    engine::EventInterpreter events(project.registry, context, reputation, quests);
    engine::TriggerSystem triggers(project.registry, events);
    triggers.set_error_listener(
        [](const AssetId&, const core::Error& error) { FAIL(error.message); });
    engine::ProgressionStore store(project.registry);
    store.set_sink(&events);
    quests.set_sink(&events);
    engine::set_experience_reward_handler(quests, store);
    engine::set_progression_action_handlers(events, store);
    REQUIRE(store.add(hero, curve));

    const auto offered = quests.offer(hero, make_id(10));
    REQUIRE(offered);
    REQUIRE(quests.activate(offered.value()));
    REQUIRE(quests.complete(offered.value()));
    CHECK(store.find(hero)->experience == 100);
    REQUIRE(events.update({}));
    CHECK(store.find(hero)->experience == 140);
    REQUIRE(events.update({}));
    CHECK(store.find(hero)->experience == 140);
    CHECK(events.idle());
}

TEST_CASE("Standard level rewards change the character once", "[progression]") {
    Project project;
    add(project.registry, std::make_shared<core::ItemDefinition>(
                              metadata(sword, AssetKind::item_definition), core::ItemData{}));
    add(project.registry, std::make_shared<core::EquipmentLayout>(
                              metadata(make_id(7), AssetKind::equipment_layout),
                              core::EquipmentLayoutData{{"hand"}, {"weapon"}}));
    auto info = metadata(make_id(5), AssetKind::character_definition);
    info.dependencies = {{make_id(7), "layout"}};
    core::CharacterData traits;
    traits.max_health = 1;
    add(project.registry, std::make_shared<core::CharacterDefinition>(info, traits));
    core::ProgressionData data;
    data.thresholds = {10};
    data.rewards = {reward("gift", 2, "item", 1, sword),
                    reward("strong", 2, "statistic", 5, {}, "strength")};
    add(project.registry, std::make_shared<core::ProgressionDefinition>(
                              metadata(make_id(6), AssetKind::progression_definition), data));
    auto character = engine::Character::create(project.registry, make_id(5));
    REQUIRE(character);
    engine::Character& person = *character.value();
    engine::ReputationStore reputation(project.registry);
    engine::ProgressionStore store(project.registry);
    Recorder sink;
    store.set_sink(&sink);
    engine::set_standard_level_reward_handlers(
        store,
        [&](const AssetId&) { return engine::QuestRewardTarget{&person, nullptr}; },
        reputation);
    REQUIRE(store.add(person.instance_id(), make_id(6)));
    REQUIRE(store.award(person.instance_id(), 10));
    REQUIRE(store.claim_rewards(person.instance_id()));
    CHECK(person.inventory().count(sword) == 1);
    CHECK(person.base_statistics().at("strength") == 5);
    REQUIRE(sink.seen.size() == 4);
    CHECK(std::get<engine::ProgressionRewardGranted>(sink.seen[3]).change.after == 5);
}
