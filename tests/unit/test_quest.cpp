#include <retroforge/engine/quest.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <variant>
#include <vector>

using namespace retroforge;
using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

AssetId new_id() { return AssetId::generate().value(); }

AssetMetadata metadata(AssetKind kind)
{
    AssetMetadata info;
    info.id = new_id();
    info.kind = kind;
    info.display_name = "Test";
    info.description = "A test asset.";
    return info;
}

QuestObjective objective(const std::string& id, const std::string& key, std::uint64_t count = 1)
{
    QuestObjective result;
    result.id = id;
    result.type = QuestObjectiveType::dialogue;
    result.key = key;
    result.count = count;
    return result;
}

QuestStep step(const std::string& id, std::vector<QuestObjective> objectives)
{
    QuestStep result;
    result.id = id;
    result.objectives = std::move(objectives);
    return result;
}

QuestData talk(std::uint64_t count = 1)
{
    QuestData data;
    data.steps = {step("talk", {objective("greet", "hello", count)})};
    return data;
}

QuestSignal said(const std::string& key, const AssetId& delivery = {})
{
    return {QuestObjectiveType::dialogue, {}, key, 1, delivery};
}

struct Context : IQuestContext {
    std::uint64_t items{};
    std::int64_t strength{};
    bool flag{};
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return items; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override
    {
        return strength;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return flag; }
};

struct Recorder : IDomainNotificationSink {
    std::vector<DomainNotification> seen;
    void publish(const DomainNotification& notification) override { seen.push_back(notification); }
    template <typename Type> std::size_t count() const
    {
        return static_cast<std::size_t>(std::count_if(seen.begin(), seen.end(), [](const auto& n) {
            return std::holds_alternative<Type>(n);
        }));
    }
};

struct World {
    AssetRegistry registry;
    Context context;
    ReputationStore reputation{registry};
    Recorder sink;
    QuestLog log{registry, context, reputation};
    AssetId hero = new_id();
    int granted{};

    World()
    {
        log.set_sink(&sink);
        log.set_reward_handler("test", [this](const auto&, const auto&) {
            ++granted;
            return Result<void>::success();
        });
    }
    AssetId add(const QuestData& data)
    {
        const auto info = metadata(AssetKind::quest_definition);
        REQUIRE(registry.register_asset(std::make_shared<const QuestDefinition>(info, data)));
        return info.id;
    }
    AssetId guild()
    {
        const auto info = metadata(AssetKind::reputation_definition);
        REQUIRE(registry.register_asset(std::make_shared<const ReputationDefinition>(
            info, ReputationData{ReputationTargetType::faction, 0, 100, 0,
                                 {{"new", "New", 0, 49}, {"trusted", "Trusted", 50, 100}}})));
        return info.id;
    }
    AssetId start(const QuestData& data)
    {
        const auto id = log.create_runtime(hero, data);
        REQUIRE(id);
        REQUIRE(log.activate(id.value()));
        return id.value();
    }
    QuestStatus status(const AssetId& id) const { return log.find(id)->status; }
};

QuestData rewarded()
{
    QuestData data = talk();
    data.rewards = {{"r", "test", {}, {}, 1}};
    return data;
}

} // namespace

TEST_CASE("Quest definitions validate and serialize", "[quest]")
{
    QuestData data = rewarded();
    data.category = "main";
    data.requirements = {{QuestRequirementType::statistic, {}, "strength", 2, 9}};
    data.steps.push_back(step("leave", {objective("bye", "bye", 3)}));
    data.steps.front().branches = {{"leave", data.requirements, true}};
    const QuestDefinition definition{metadata(AssetKind::quest_definition), data};
    REQUIRE(definition.validate());
    const JsonQuestDefinitionCodec codec;
    const auto text = codec.serialize(definition);
    REQUIRE(text);
    const auto read = codec.deserialize(text.value());
    REQUIRE(read);
    CHECK(std::dynamic_pointer_cast<const QuestDefinition>(read.value())->data() == data);
    CHECK_FALSE(codec.deserialize("{}"));

    auto loop = data;
    loop.steps.back().branches = {{"talk", {}, false}};
    CHECK_FALSE(validate_quest_data(loop));
    auto duplicate = data;
    duplicate.steps.back().objectives.front().id = "greet";
    CHECK_FALSE(validate_quest_data(duplicate));
    CHECK_FALSE(validate_quest_data(QuestData{}));
}

TEST_CASE("Quest requirements and prerequisites gate availability", "[quest]")
{
    World world;
    const auto guild = world.guild();
    const auto first = world.add(talk());
    QuestData data = talk();
    data.requirements = {
        {QuestRequirementType::quest_status, first},
        {QuestRequirementType::statistic, {}, "strength", 5},
        {QuestRequirementType::world, {}, "gate_open"},
        {QuestRequirementType::reputation, guild, {}, {}, {}, "trusted"}};
    const auto second = world.add(data);

    const auto offered = world.log.offer(world.hero, first);
    REQUIRE(offered);
    CHECK_FALSE(world.log.offer(world.hero, first)); // Already open.
    REQUIRE(world.log.activate(offered.value()));
    world.context.strength = 5;
    world.context.flag = true;
    REQUIRE(world.reputation.set(world.hero, guild, 50));
    CHECK_FALSE(world.log.is_available(world.hero, second).value());
    REQUIRE(world.log.report(world.hero, said("hello")));
    CHECK(world.status(offered.value()) == QuestStatus::completed);
    CHECK(world.log.is_available(world.hero, second).value());
    REQUIRE(world.reputation.set(world.hero, guild, 49));
    CHECK_FALSE(world.log.offer(world.hero, second));
    CHECK_FALSE(world.log.offer(world.hero, first)); // Not repeatable.
}

TEST_CASE("Quests progress independently and validate transitions", "[quest]")
{
    World world;
    const auto one = world.start(talk(2));
    const auto two = world.start(talk(3));
    const auto delivery = new_id();
    REQUIRE(world.log.report(world.hero, said("hello", delivery)));
    REQUIRE(world.log.report(world.hero, said("hello", delivery))); // Duplicate.
    CHECK(world.log.find(one)->progress.at("greet") == 1);
    REQUIRE(world.log.report(world.hero, said("hello")));
    CHECK(world.status(one) == QuestStatus::completed);
    CHECK(world.status(two) == QuestStatus::active);
    CHECK_FALSE(world.log.progress(one, "greet"));
    CHECK_FALSE(world.log.fail(one));
    CHECK_FALSE(world.log.activate(two));
    REQUIRE(world.log.abandon(two));
    CHECK_FALSE(world.log.complete(two));
    const auto offered = world.log.create_runtime(world.hero, talk());
    REQUIRE(offered);
    CHECK_FALSE(world.log.complete(offered.value()));
    REQUIRE(world.log.fail(offered.value()));
    CHECK(world.sink.count<QuestAvailable>() == 3);
    CHECK(world.sink.count<QuestActivated>() == 2);
    CHECK(world.sink.count<QuestObjectiveCompleted>() == 1);
    CHECK(world.sink.count<QuestStepCompleted>() == 1);
    CHECK(world.sink.count<QuestCompleted>() == 1);
    CHECK(world.sink.count<QuestAbandoned>() == 1);
    CHECK(world.sink.count<QuestFailed>() == 1);
}

TEST_CASE("Quest steps order objectives and branch", "[quest]")
{
    World world;
    QuestData data;
    data.steps = {step("start", {objective("a", "a"), objective("b", "b")}),
                  step("good", {objective("g", "g")}), step("bad", {objective("x", "x")})};
    data.steps[0].branches = {{"good", {{QuestRequirementType::world, {}, "kind"}}, false},
                              {"bad", {}, true}};
    data.steps[1].final = true;

    const auto first = world.start(data);
    CHECK_FALSE(world.log.progress(first, "b")); // Sequential.
    REQUIRE(world.log.progress(first, "a"));
    CHECK_FALSE(world.log.choose_branch(first, "bad")); // Step not completed.
    REQUIRE(world.log.progress(first, "b"));
    CHECK(world.log.find(first)->current_step == "start"); // Waits.
    world.context.flag = true;
    world.log.refresh(world.hero);
    CHECK(world.log.find(first)->current_step == "good");
    REQUIRE(world.log.complete_step(first));
    CHECK(world.status(first) == QuestStatus::completed);

    world.context.flag = false;
    data.steps[0].sequential = false;
    const auto second = world.start(data);
    REQUIRE(world.log.progress(second, "b"));
    REQUIRE(world.log.progress(second, "a"));
    REQUIRE(world.log.choose_branch(second, "bad"));
    REQUIRE(world.log.report(world.hero, said("x")));
    CHECK(world.status(second) == QuestStatus::completed);
}

TEST_CASE("Checked objectives follow items, reputation and quest state", "[quest]")
{
    World world;
    const auto guild = world.guild();
    const auto item_info = metadata(AssetKind::item_definition);
    ItemData item;
    REQUIRE(world.registry.register_asset(
        std::make_shared<const ItemDefinition>(item_info, item)));
    const auto other = world.add(talk());

    QuestObjective collect;
    collect.id = "collect";
    collect.type = QuestObjectiveType::item_collection;
    collect.target = item_info.id;
    collect.count = 3;
    QuestObjective trust;
    trust.id = "trust";
    trust.type = QuestObjectiveType::reputation;
    trust.target = guild;
    trust.minimum = 10;
    QuestObjective finish;
    finish.id = "finish";
    finish.type = QuestObjectiveType::quest_state;
    finish.target = other;
    QuestData data;
    data.steps = {step("s", {collect, trust, finish})};

    world.context.items = 2;
    const auto id = world.start(data);
    CHECK(world.log.find(id)->progress.at("collect") == 2);
    world.context.items = 1;
    world.log.refresh(world.hero);
    CHECK(world.log.find(id)->progress.at("collect") == 1);
    world.context.items = 3;
    REQUIRE(world.reputation.set(world.hero, guild, 10));
    world.log.refresh(world.hero);
    const auto required = world.log.offer(world.hero, other);
    REQUIRE(required);
    REQUIRE(world.log.activate(required.value()));
    REQUIRE(world.log.complete(required.value()));
    CHECK(world.status(id) == QuestStatus::completed);
}

TEST_CASE("Quest rewards are granted once and can be retried", "[quest]")
{
    World world;
    QuestData data = rewarded();
    data.rewards.push_back({"later", "custom", {}, {}, 1});
    const auto id = world.start(data);
    REQUIRE(world.log.report(world.hero, said("hello")));
    CHECK(world.granted == 1);
    CHECK_FALSE(world.log.claim_rewards(id)); // No "custom" handler.
    int custom = 0;
    world.log.set_reward_handler("custom", [&](const auto&, const auto&) {
        ++custom;
        CHECK(world.log.claim_rewards(id)); // Re-entry grants nothing more.
        return Result<void>::success();
    });
    REQUIRE(world.log.claim_rewards(id));
    REQUIRE(world.log.claim_rewards(id));
    CHECK(custom == 1);
    CHECK(world.granted == 1);

    const auto saved = world.log.serialize();
    REQUIRE(saved);
    REQUIRE(world.log.load(saved.value()));
    REQUIRE(world.log.claim_rewards(id));
    REQUIRE(world.log.report(world.hero, said("hello")));
    CHECK(custom == 1);
    CHECK(world.granted == 1);
}

TEST_CASE("Built-in quest rewards change their owners", "[quest]")
{
    World world;
    const auto guild = world.guild();
    const auto coin = new_id();
    Wallet wallet{world.registry};
    set_standard_reward_handlers(
        world.log, [&](const AssetId&) { return QuestRewardTarget{nullptr, &wallet}; },
        world.reputation);
    QuestData data = talk();
    data.rewards = {{"rep", "reputation", guild, {}, 60}, {"stat", "statistic", {}, "luck", 1}};
    // A reputation reward satisfies another quest without any external call.
    QuestData follow;
    QuestObjective trust;
    trust.id = "trust";
    trust.type = QuestObjectiveType::reputation;
    trust.target = guild;
    trust.level = "trusted";
    follow.steps = {step("s", {trust})};
    const auto waiting = world.start(follow);
    const auto id = world.start(data);
    REQUIRE(world.log.report(world.hero, said("hello")));
    CHECK(world.reputation.value(world.hero, guild).value() == 60);
    CHECK(world.status(waiting) == QuestStatus::completed);
    CHECK_FALSE(world.log.claim_rewards(id)); // No character for the statistic.
    CHECK(world.log.find(id)->claimed_rewards.count("rep") == 1);
    CHECK(wallet.balance(coin) == 0);
}

TEST_CASE("Runtime quest content survives save and restore", "[quest]")
{
    World world;
    const auto definition = world.add(talk());
    const auto offered = world.log.offer(world.hero, definition);
    REQUIRE(offered);
    const auto id = offered.value();
    REQUIRE(world.log.activate(id));
    REQUIRE(world.log.add_objective(id, "talk", objective("extra", "more")));
    REQUIRE(world.log.add_step(id, step("after", {objective("last", "end")})));
    CHECK_FALSE(world.log.add_step(id, step("after", {objective("again", "end")})));
    const auto runtime = world.start(rewarded());
    CHECK(find_quest_definition(world.registry, definition).value()->data() == talk());

    const auto saved = world.log.serialize();
    REQUIRE(saved);
    QuestLog restored{world.registry, world.context, world.reputation};
    REQUIRE(restored.load(saved.value()));
    CHECK(restored.serialize().value() == saved.value());
    CHECK(restored.find(runtime)->content == rewarded());
    REQUIRE(restored.report(world.hero, said("hello")));
    REQUIRE(restored.report(world.hero, said("more")));
    REQUIRE(restored.report(world.hero, said("end")));
    CHECK(restored.find(id)->status == QuestStatus::completed);
    CHECK_FALSE(restored.add_objective(id, "talk", objective("late", "late")));

    auto broken = saved.value();
    broken.replace(broken.find("\"active\""), 8, "\"nope\"");
    CHECK_FALSE(restored.load(broken));
    CHECK_FALSE(restored.load("{}"));
    CHECK_FALSE(restored.load("not json"));
    CHECK(restored.find(id)->status == QuestStatus::completed); // Unchanged.
}

TEST_CASE("Character quest context and rewards use the character and wallet", "[quest]")
{
    World world;
    const auto add = [&](auto asset) {
        REQUIRE(world.registry.register_asset(asset));
        return asset->id();
    };
    const auto layout = add(std::make_shared<const EquipmentLayout>(
        metadata(AssetKind::equipment_layout), EquipmentLayoutData{{"hand"}, {"weapon"}}));
    const auto item = add(std::make_shared<const ItemDefinition>(
        metadata(AssetKind::item_definition), ItemData{}));
    const auto coin = add(std::make_shared<const CurrencyDefinition>(
        metadata(AssetKind::currency_definition), CurrencyData{{{"c", 1}}, 0}));
    auto info = metadata(AssetKind::character_definition);
    info.dependencies = {{layout, "layout"}};
    const auto definition = add(std::make_shared<const CharacterDefinition>(
        info, CharacterData{{{"strength", 5}}, 20, movement_capability::walk, {}, "", 4, 50}));
    auto made = Character::create(world.registry, definition);
    REQUIRE(made);
    Character& character = *made.value();
    const auto owner = character.instance_id();
    const CharacterQuestContext context{[&](const AssetId&) { return &character; }};
    Wallet wallet{world.registry};
    QuestLog log{world.registry, context, world.reputation};
    set_standard_reward_handlers(
        log, [&](const AssetId&) { return QuestRewardTarget{&character, &wallet}; },
        world.reputation);

    QuestData data = talk();
    data.requirements = {{QuestRequirementType::statistic, {}, "strength", 5}};
    data.rewards = {{"i", "item", item, {}, 2},
                    {"c", "currency", coin, {}, 7},
                    {"s", "statistic", {}, "strength", 3}};
    const auto id = log.create_runtime(owner, data);
    REQUIRE(id);
    REQUIRE(log.activate(id.value()));
    REQUIRE(log.report(owner, said("hello")));
    CHECK(character.inventory().count(item) == 2);
    CHECK(wallet.balance(coin) == 7);
    CHECK(character.base_statistics().at("strength") == 8);
    CHECK(context.item_count(owner, item) == 2);
    CHECK(context.statistic(owner, "strength") == 8);
}
