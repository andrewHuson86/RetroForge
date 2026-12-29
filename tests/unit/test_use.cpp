// Phase 14.8d: item use, temporary spell access and costs.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/event_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/progression_definition.hpp>
#include <retroforge/engine/item_use.hpp>
#include <retroforge/engine/quest.hpp>

using namespace retroforge;
using core::AssetId;
using core::AssetKind;
using core::UseTarget;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId ability = make_id(1);
const AssetId burn = make_id(2);
const AssetId spark = make_id(3);
const AssetId potion = make_id(4);
const AssetId coin = make_id(5);
const AssetId key = make_id(6);
const AssetId tree = make_id(7);
const AssetId curve = make_id(8);
const AssetId layout = make_id(9);
const AssetId person = make_id(10);
const AssetId door = make_id(100);

core::AssetMetadata metadata(AssetId id, AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

core::ItemData potion_data() {
    core::ItemData item;
    item.stack_limit = 10;
    item.usable = true;
    item.consumable = true;
    item.use = core::ItemUseData{};
    item.use->effects = {burn};
    item.use->spells = {{spark, 0, 2}};
    return item;
}

core::SkillTreeData tree_data() {
    core::SkillNode node;
    node.id = "root";
    node.branch = "main";
    node.max_rank = 2;
    node.cost = 0;
    core::QuestRequirement strong;
    strong.type = core::QuestRequirementType::statistic;
    strong.key = "strength";
    strong.minimum = 5;
    node.requirements = {strong};
    node.item_costs = {{potion, 2}};
    node.currency_costs = {{coin, 10}};
    return {{"main"}, {node}};
}

struct EventContext final : engine::IEventContext {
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

struct Project {
    core::AssetRegistry registry;
    engine::ProgressionStore progression{registry};
    engine::SkillStore skills{registry, progression};
    engine::EffectStore effects{registry};
    engine::SpellStore spells{registry, skills, effects};
    engine::ItemUser items{registry, effects, spells};
    engine::ReputationStore reputation{registry};
    std::unique_ptr<engine::Character> hero;
    engine::Wallet wallet{registry};
    engine::CharacterQuestContext context{[this](const AssetId&) { return hero.get(); }};
    engine::QuestLog quests{registry, context, reputation};

    Project() {
        add<core::AbilityDefinition>(ability, AssetKind::ability_definition,
                                     core::AbilityData{core::AbilityActivation::activated});
        core::EffectData damage;
        damage.actions = {{core::EffectPhase::apply, "health", "", -5}};
        add<core::EffectDefinition>(burn, AssetKind::effect_definition, damage);
        core::SpellData spell;
        spell.ability = ability;
        spell.effects = {burn};
        spell.currency_costs = {{coin, 3}};
        add<core::SpellDefinition>(spark, AssetKind::spell_definition, spell);
        add<core::ItemDefinition>(potion, AssetKind::item_definition, potion_data());
        core::ItemData opener;
        opener.usable = true;
        opener.use = core::ItemUseData{};
        opener.use->target = UseTarget::object;
        opener.use->range = 5;
        opener.use->interaction = "unlock";
        add<core::ItemDefinition>(key, AssetKind::item_definition, opener);
        core::CurrencyData money;
        money.denominations = {{"coin", 1}};
        add<core::CurrencyDefinition>(coin, AssetKind::currency_definition, money);
        add<core::SkillTreeDefinition>(tree, AssetKind::skill_tree_definition, tree_data());
        core::ProgressionData levels;
        levels.thresholds = {10};
        levels.rewards = {{"gift", 2, "spell_charges", spark, "", 1}};
        add<core::ProgressionDefinition>(curve, AssetKind::progression_definition, levels);

        add<core::EquipmentLayout>(layout, AssetKind::equipment_layout,
                                   core::EquipmentLayoutData{{"hand"}, {"weapon"}});
        auto info = metadata(person, AssetKind::character_definition);
        info.dependencies = {{layout, "layout"}};
        REQUIRE(registry.register_asset(std::make_shared<core::CharacterDefinition>(
            info, core::CharacterData{{{"strength", 5}}, 20, core::movement_capability::walk,
                                      {"talk"}, "follower", 4, 50})));
        auto made = engine::Character::create(registry, person);
        REQUIRE(made);
        hero = std::move(made.value());
        engine::set_health_effect_handler(effects, [this](const AssetId&) { return hero.get(); });
        spells.set_wallet_handler([this](const AssetId&) { return &wallet; });
        REQUIRE(progression.add(id(), curve));
    }

    template <typename Definition, typename Data>
    void add(AssetId asset, AssetKind kind, const Data& data) {
        REQUIRE(registry.register_asset(
            std::make_shared<Definition>(metadata(asset, kind), data)));
    }
    AssetId id() const { return hero->instance_id(); }
};

template <typename Result> std::string code(const Result& result) {
    return result ? "" : result.error().code;
}

} // namespace

TEST_CASE("A consumable item applies effects and lends a spell", "[use]") {
    Project p;
    CHECK(code(p.items.use(*p.hero, {potion, {}, 0})) == "items.missing");
    REQUIRE(p.hero->inventory().add(potion, 2));
    struct Sink final : engine::IDomainNotificationSink {
        int count{};
        void publish(const engine::DomainNotification& note) override {
            const auto& used = std::get<engine::GameplayNotification>(note);
            CHECK(used.category == core::TriggerCategory::item_used);
            CHECK(std::get<AssetId>(used.fields.at("item_id")) == potion);
            ++count;
        }
    } sink;
    p.items.set_sink(&sink);
    const auto used = p.items.use(*p.hero, {potion, {}, 0});
    REQUIRE(used);
    CHECK(used.value().definition == potion);
    CHECK(used.value().target == p.id());
    CHECK(p.hero->health() == 15);
    CHECK(p.hero->inventory().count(potion) == 1);
    REQUIRE(p.spells.temporary(p.id(), spark, potion) != nullptr);
    CHECK(p.spells.temporary(p.id(), spark, potion)->charges == 2);
    CHECK(sink.count == 1);
}

TEST_CASE("Currency pays for a spell", "[use]") {
    Project p;
    REQUIRE(p.spells.grant_temporary(p.id(), spark, potion, {0, 2}));
    CHECK(code(p.spells.cast(*p.hero, {spark, {}, 0})) == "spells.cost");
    CHECK(p.spells.temporary(p.id(), spark, potion)->charges == 2);
    REQUIRE(p.wallet.add(coin, 4));
    REQUIRE(p.spells.cast(*p.hero, {spark, {}, 0}));
    CHECK(p.wallet.balance(coin) == 1);
}

TEST_CASE("An item works on a world object and is kept", "[use]") {
    Project p;
    REQUIRE(p.hero->inventory().add(key, 1));
    CHECK(code(p.items.use(*p.hero, {key, door, 1})) == "items.handler");
    int opened = 0;
    p.items.set_object_handlers(
        [](const engine::UseResult&, const std::string&) { return core::Result<void>::success(); },
        [&](const engine::UseResult&, const std::string&) {
            ++opened;
            return core::Result<void>::success();
        });
    CHECK(code(p.items.use(*p.hero, {key, door, 6})) == "items.range");
    CHECK(code(p.items.use(*p.hero, {key, {}, 1})) == "items.target");
    REQUIRE(p.items.use(*p.hero, {key, door, 5}));
    CHECK(opened == 1);
    CHECK(p.hero->inventory().count(key) == 1);
}

TEST_CASE("Level, quest and event sources lend spells", "[use]") {
    Project p;
    engine::set_spell_reward_handlers(p.progression, p.spells);
    REQUIRE(p.progression.award(p.id(), 10));
    REQUIRE(p.spells.temporary(p.id(), spark, spark) != nullptr);
    CHECK(p.spells.temporary(p.id(), spark, spark)->charges == 1);

    engine::set_spell_reward_handlers(p.quests, p.spells);
    core::QuestData quest;
    quest.name = "q";
    core::QuestStep step;
    step.id = "s";
    step.objectives = {{}};
    step.objectives[0].id = "o";
    step.objectives[0].key = "k";
    quest.steps = {step};
    quest.rewards = {{"r", "spell_timed", spark, "", 500}};
    const auto made = p.quests.create_runtime(p.id(), quest);
    REQUIRE(made);
    REQUIRE(p.quests.activate(made.value()));
    REQUIRE(p.quests.complete(made.value()));
    CHECK(p.spells.temporary(p.id(), spark, spark)->remaining_ms == 500);

    EventContext context;
    engine::EventInterpreter events(p.registry, context, p.reputation, p.quests);
    engine::set_spell_action_handlers(events, p.spells);
    core::EventAction action;
    action.id = "lend";
    action.type = "spell.grant";
    action.parameters = {{"spell", core::literal(spark)},
                         {"source", core::literal(door)},
                         {"charges", core::literal(std::int64_t{3})}};
    core::EventData event;
    event.actions = {action};
    p.add<core::EventDefinition>(make_id(20), AssetKind::event_definition, event);
    engine::EventRequest request;
    request.event = {core::DefinitionScope::asset, make_id(20)};
    request.actor = p.id();
    REQUIRE(events.start(request));
    REQUIRE(events.update({}));
    REQUIRE(p.spells.temporary(p.id(), spark, door) != nullptr);
    CHECK(p.spells.temporary(p.id(), spark, door)->charges == 3);
}

TEST_CASE("A skill node needs statistics and takes items and currency", "[use]") {
    Project p;
    CHECK(code(p.skills.learn_node(p.id(), tree, "root")) == "skills.requirement");
    engine::set_quest_requirements(p.skills, p.quests);
    CHECK(code(p.skills.learn_node(p.id(), tree, "root")) == "skills.cost");
    p.skills.set_payer_handler([&](const AssetId&) {
        return engine::QuestRewardTarget{p.hero.get(), &p.wallet};
    });
    REQUIRE(p.hero->inventory().add(potion, 3));
    REQUIRE(p.wallet.add(coin, 9));
    CHECK(code(p.skills.learn_node(p.id(), tree, "root")) == "skills.cost");
    CHECK(p.hero->inventory().count(potion) == 3);
    REQUIRE(p.wallet.add(coin, 1));
    REQUIRE(p.skills.learn_node(p.id(), tree, "root"));
    CHECK(p.skills.rank(p.id(), tree, "root") == 1);
    CHECK(p.hero->inventory().count(potion) == 1);
    CHECK(p.wallet.balance(coin) == 0);
    REQUIRE(p.hero->set_statistic("strength", 4));
    CHECK(code(p.skills.learn_node(p.id(), tree, "root")) == "skills.requirement");
}

TEST_CASE("Use and cost definitions round trip and are checked", "[use]") {
    Project p;
    const core::JsonItemDefinitionCodec item_codec;
    const core::ItemDefinition item(metadata(potion, AssetKind::item_definition), potion_data());
    const auto item_text = item_codec.serialize(item);
    REQUIRE(item_text);
    const auto item_loaded = item_codec.deserialize(item_text.value());
    REQUIRE(item_loaded);
    CHECK(dynamic_cast<const core::ItemDefinition&>(*item_loaded.value()).data() ==
          potion_data());

    const core::JsonSkillTreeDefinitionCodec tree_codec;
    const core::SkillTreeDefinition skills(metadata(tree, AssetKind::skill_tree_definition),
                                           tree_data());
    const auto tree_text = tree_codec.serialize(skills);
    REQUIRE(tree_text);
    const auto tree_loaded = tree_codec.deserialize(tree_text.value());
    REQUIRE(tree_loaded);
    CHECK(dynamic_cast<const core::SkillTreeDefinition&>(*tree_loaded.value()).data() ==
          tree_data());

    const core::JsonSpellDefinitionCodec spell_codec;
    const auto spell = core::find_spell_definition(p.registry, spark);
    REQUIRE(spell);
    const auto spell_text = spell_codec.serialize(*spell.value());
    REQUIRE(spell_text);
    const auto spell_loaded = spell_codec.deserialize(spell_text.value());
    REQUIRE(spell_loaded);
    CHECK(dynamic_cast<const core::SpellDefinition&>(*spell_loaded.value()).data() ==
          spell.value()->data());

    auto unusable = potion_data();
    unusable.usable = false;
    CHECK_FALSE(core::ItemDefinition(metadata(potion, AssetKind::item_definition), unusable)
                    .validate());
    auto broken = potion_data();
    broken.use->effects = {coin};
    CHECK_FALSE(core::check_item_use_references(broken, p.registry));
    auto missing = tree_data();
    missing.nodes[0].currency_costs = {{burn, 1}};
    CHECK_FALSE(core::check_skill_tree_references(missing, p.registry));
    CHECK(core::check_skill_tree_references(tree_data(), p.registry));
}
