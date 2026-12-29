// Phase 14.9: crafting recipes.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/quest_definition.hpp>
#include <retroforge/core/recipe_definition.hpp>
#include <retroforge/core/skill_definition.hpp>
#include <retroforge/engine/crafting.hpp>
#include <retroforge/engine/trigger_system.hpp>

#include <memory>
#include <vector>

using namespace retroforge;
using core::AssetId;
using core::AssetKind;
using core::ToolMode;
using Kind = engine::CraftingShortfallKind;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId wood = make_id(1);
const AssetId iron = make_id(2);
const AssetId axe = make_id(3);
const AssetId nail = make_id(4);
const AssetId hammer = make_id(5);
const AssetId mould = make_id(6);
const AssetId coin = make_id(7);
const AssetId recipe = make_id(8);
const AssetId quest = make_id(9);
const AssetId smith = make_id(50);

core::AssetMetadata metadata(AssetId id, AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

core::RecipeData recipe_data() {
    core::RecipeData data;
    data.description = "An axe";
    data.inputs = {{wood, 2}, {iron, 3}};
    data.outputs = {{axe, 1}, {nail, 4}};
    data.tools = {{hammer, ToolMode::damaged, 4}, {mould, ToolMode::retained, 0}};
    data.currency_costs = {{coin, 5}};
    return data;
}

struct Notes final : engine::IDomainNotificationSink {
    std::vector<engine::DomainNotification> all;
    void publish(const engine::DomainNotification& note) override { all.push_back(note); }
};

struct Project {
    core::AssetRegistry registry;
    engine::Inventory bag{registry};
    engine::Inventory chest{registry};
    engine::Wallet wallet{registry};
    engine::CraftingService crafting{registry};
    Notes notes;

    void item(AssetId id, std::uint32_t stack, std::uint32_t durability = 0) {
        core::ItemData data;
        data.stack_limit = stack;
        data.max_durability = durability;
        REQUIRE(registry.register_asset(std::make_shared<core::ItemDefinition>(
            metadata(id, AssetKind::item_definition), data)));
    }
    void add_recipe(AssetId id, core::RecipeData data) {
        REQUIRE(registry.register_asset(std::make_shared<core::RecipeDefinition>(
            metadata(id, AssetKind::recipe_definition), std::move(data))));
    }
    explicit Project(core::RecipeData data = recipe_data()) {
        item(wood, 10);
        item(iron, 10);
        item(axe, 1);
        item(nail, 10);
        item(hammer, 1, 10);
        item(mould, 1);
        core::CurrencyData money;
        money.denominations = {{"coin", 1}};
        REQUIRE(registry.register_asset(std::make_shared<core::CurrencyDefinition>(
            metadata(coin, AssetKind::currency_definition), money)));
        add_recipe(recipe, std::move(data));
        crafting.set_sink(&notes);
    }
    void stock() {
        REQUIRE(bag.add(wood, 3));
        REQUIRE(bag.add(iron, 1));
        REQUIRE(chest.add(iron, 2));
        REQUIRE(bag.add(hammer, 1));
        REQUIRE(chest.add(mould, 1));
        REQUIRE(wallet.add(coin, 8));
    }
    engine::CraftingRequest request(AssetId id = recipe) {
        return {id, smith, {&bag, &chest}, &bag, &wallet};
    }
    std::vector<std::string> state() {
        return {bag.serialize().value(), chest.serialize().value(), wallet.serialize().value()};
    }
};

} // namespace

TEST_CASE("Crafting takes and makes exactly the configured amounts", "[crafting]") {
    Project p;
    p.stock();
    int changes = 0;
    // Every change is committed before the first listener runs.
    p.bag.set_listener([&](const auto&) {
        ++changes;
        CHECK(p.chest.count(iron) == 0);
        CHECK(p.wallet.balance(coin) == 3);
    });
    REQUIRE(p.crafting.craft(p.request()));
    CHECK(changes == 1);
    CHECK(p.bag.count(wood) == 1);
    CHECK(p.bag.count(iron) == 0);
    CHECK(p.bag.count(axe) == 1);
    CHECK(p.bag.count(nail) == 4);
    CHECK(p.chest.count(mould) == 1);
    CHECK(p.bag.find_item(hammer).front().durability == 6);
    REQUIRE(p.notes.all.size() == 1);
    CHECK(std::get<engine::ItemCrafted>(p.notes.all[0]).recipe_id == recipe);

    // Persistence: results are ordinary inventory and wallet state.
    engine::Inventory loaded{p.registry};
    REQUIRE(loaded.load(p.bag.serialize().value()));
    CHECK(loaded.find_item(hammer).front().durability == 6);
    CHECK(loaded.count(nail) == 4);
}

TEST_CASE("Queries report what is missing and change nothing", "[crafting]") {
    auto data = recipe_data();
    data.conditions = {"at_forge"};
    Project p{data};
    REQUIRE(p.bag.add(wood, 1));
    const auto before = p.state();
    const auto report = p.crafting.query(p.request());
    REQUIRE(report);
    std::vector<Kind> kinds;
    for (const auto& entry : report.value().missing) kinds.push_back(entry.kind);
    CHECK(kinds == std::vector<Kind>{Kind::condition, Kind::tool, Kind::tool, Kind::input,
                                     Kind::input, Kind::currency_cost});
    const auto failed = p.crafting.craft(p.request());
    REQUIRE_FALSE(failed);
    CHECK(failed.error().code == "crafting.missing");
    CHECK(p.state() == before);
    REQUIRE(p.notes.all.size() == 1); // The query published nothing.
    CHECK(std::get<engine::CraftingFailed>(p.notes.all[0]).reason == "crafting.missing");

    p.crafting.set_condition_handler([](const auto&, const auto&) { return true; });
    p.stock();
    CHECK(p.crafting.query(p.request()).value().craftable());
}

TEST_CASE("Full outputs and worn tools leave everything unchanged", "[crafting]") {
    Project p;
    p.stock();
    engine::Inventory small{p.registry};
    engine::InventoryLimits limits;
    limits.max_stacks = 1;
    REQUIRE(small.set_limits(limits));
    auto request = p.request();
    request.output = &small;
    const auto before = p.state();
    const auto full = p.crafting.craft(request);
    REQUIRE_FALSE(full);
    CHECK(full.error().code == "crafting.capacity");
    CHECK(p.state() == before);
    CHECK(small.stacks().empty());

    // Ten durability lasts two crafts of four, not three.
    for (int i = 0; i < 2; ++i) {
        REQUIRE(p.bag.add(wood, 2));
        REQUIRE(p.bag.add(iron, 3));
        REQUIRE(p.wallet.add(coin, 5));
        REQUIRE(p.crafting.craft(p.request()));
    }
    REQUIRE(p.bag.add(wood, 2));
    REQUIRE(p.bag.add(iron, 3));
    REQUIRE(p.wallet.add(coin, 5));
    const auto worn = p.crafting.query(p.request());
    REQUIRE(worn.value().missing.size() == 1);
    CHECK(worn.value().missing[0].available == 2);
}

TEST_CASE("Consumed tools and item costs are taken", "[crafting]") {
    core::RecipeData data;
    data.inputs = {{wood, 2}}; // Two units of one item are enough.
    data.outputs = {{wood, 1}};
    data.tools = {{mould, ToolMode::consumed, 0}};
    data.item_costs = {{nail, 3}};
    Project p{data};
    REQUIRE(p.bag.add(wood, 2));
    REQUIRE(p.bag.add(mould, 1));
    REQUIRE(p.bag.add(nail, 3));
    REQUIRE(p.crafting.craft(p.request()));
    CHECK(p.bag.count(wood) == 1);
    CHECK(p.bag.count(mould) == 0);
    CHECK(p.bag.count(nail) == 0);
}

TEST_CASE("Abilities and requirements come from skills and quests", "[crafting]") {
    auto data = recipe_data();
    data.abilities = {make_id(21)};
    core::QuestRequirement need;
    need.type = core::QuestRequirementType::item;
    need.target = nail;
    need.minimum = 1;
    data.requirements = {need};
    Project p{data};
    REQUIRE(p.registry.register_asset(std::make_shared<core::AbilityDefinition>(
        metadata(make_id(21), AssetKind::ability_definition), core::AbilityData{})));
    engine::ProgressionStore progression{p.registry};
    engine::SkillStore skills{p.registry, progression};
    const engine::CharacterQuestContext context{
        [](const AssetId&) -> engine::Character* { return nullptr; }};
    engine::ReputationStore reputation{p.registry};
    engine::QuestLog log{p.registry, context, reputation};
    engine::set_skill_abilities(p.crafting, skills);
    engine::set_quest_requirements(p.crafting, log);
    p.stock();
    const auto report = p.crafting.query(p.request());
    REQUIRE(report.value().missing.size() == 2);
    CHECK(report.value().missing[0].kind == Kind::requirement);
    CHECK(report.value().missing[1].kind == Kind::ability);
    REQUIRE(skills.grant_ability(smith, make_id(21)));
    CHECK(p.crafting.query(p.request()).value().missing.size() == 1);
}

TEST_CASE("Invalid recipes and requests are rejected", "[crafting]") {
    const auto invalid = [](auto change) {
        auto data = recipe_data();
        change(data);
        return !core::RecipeDefinition{metadata(recipe, AssetKind::recipe_definition), data}
                    .validate();
    };
    CHECK(invalid([](auto& d) { d.inputs = {{wood, 1}}; }));
    CHECK(invalid([](auto& d) { d.inputs[wood] = 0; }));
    CHECK(invalid([](auto& d) { d.outputs.clear(); }));
    CHECK(invalid([](auto& d) { d.item_costs = {{wood, 1}}; }));
    CHECK(invalid([](auto& d) { d.tools[0].durability_loss = 0; }));
    CHECK(invalid([](auto& d) { d.tools[1].item = hammer; }));

    Project p;
    CHECK(core::RecipeReferenceValidator{}.validate(p.registry).messages().empty());
    auto broken = recipe_data();
    broken.tools[0].item = mould; // No durability.
    broken.tools.resize(1);
    p.add_recipe(make_id(60), broken);
    CHECK(core::RecipeReferenceValidator{}.validate(p.registry).messages().size() == 1);
    CHECK_FALSE(p.crafting.query(p.request(make_id(60))));
    auto twice = p.request();
    twice.sources = {&p.bag, &p.bag};
    CHECK_FALSE(p.crafting.query(twice));
}

TEST_CASE("Recipes round-trip through JSON", "[crafting]") {
    auto data = recipe_data();
    data.item_costs = {{make_id(20), 2}};
    data.abilities = {make_id(21)};
    core::QuestRequirement need;
    need.type = core::QuestRequirementType::world;
    need.key = "forge_lit";
    data.requirements = {need};
    data.conditions = {"at_forge"};
    const core::RecipeDefinition source{metadata(recipe, AssetKind::recipe_definition), data};
    const core::JsonRecipeDefinitionCodec codec;
    const auto text = codec.serialize(source);
    REQUIRE(text);
    const auto loaded = codec.deserialize(text.value());
    REQUIRE(loaded);
    CHECK(std::dynamic_pointer_cast<const core::RecipeDefinition>(loaded.value())->data() == data);
    CHECK_FALSE(codec.deserialize("{}"));
}

TEST_CASE("Crafting notifications progress quests", "[crafting]") {
    Project p;
    core::QuestData data;
    core::QuestObjective make;
    make.id = "make";
    make.type = core::QuestObjectiveType::interaction;
    make.target = recipe;
    make.key = "crafted";
    core::QuestStep step;
    step.id = "forge";
    step.objectives = {make};
    data.steps = {step};
    REQUIRE(p.registry.register_asset(std::make_shared<core::QuestDefinition>(
        metadata(quest, AssetKind::quest_definition), data)));
    const engine::CharacterQuestContext context{
        [](const AssetId&) -> engine::Character* { return nullptr; }};
    engine::ReputationStore reputation{p.registry};
    engine::QuestLog log{p.registry, context, reputation};
    const auto instance = log.offer(smith, quest);
    REQUIRE(instance);
    REQUIRE(log.activate(instance.value()));
    p.stock();
    REQUIRE(p.crafting.craft(p.request()));
    REQUIRE(engine::report_crafting(log, std::get<engine::ItemCrafted>(p.notes.all[0])));
    CHECK(log.find(instance.value())->status == core::QuestStatus::completed);
}
