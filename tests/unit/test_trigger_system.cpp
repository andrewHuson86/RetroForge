#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/trigger_system.hpp>

#include <algorithm>

using namespace retroforge;
using core::AssetId;
using core::TriggerCategory;
using C = TriggerCategory;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

class Context final : public engine::IEventContext {
public:
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return open; }
    std::optional<core::EventValue> game_variable(const AssetId&,
                                                  const std::string&) const override {
        return std::nullopt;
    }
    bool open{true};
};

core::AssetMetadata metadata(AssetId id, core::AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

// Events only record that they ran, through the "test.mark" action.
struct Game {
    core::AssetRegistry registry;
    Context context;
    engine::ReputationStore reputation{registry};
    engine::QuestLog quests{registry, context, reputation};
    engine::EventInterpreter events{registry, context, reputation, quests};
    engine::TriggerSystem triggers{registry, events};
    std::vector<std::int64_t> ran;
    std::vector<AssetId> errors;
    AssetId actor = make_id(200);

    Game() {
        core::ActionSchema schema;
        schema.parameters.emplace("mark",
                                  core::ActionParameter{core::ValueType::integer});
        REQUIRE(events.register_action("test.mark", schema, [this](const auto& call) {
            ran.push_back(std::get<std::int64_t>(call.parameters.at("mark")));
            return engine::ActionResult::success(std::nullopt);
        }));
        triggers.set_error_listener(
            [this](const AssetId& id, const core::Error&) { errors.push_back(id); });
        quests.set_sink(&events);
        reputation.set_sink(&events);
    }

    // An event asset with ID n that records n.
    core::EventRef event(std::uint8_t n) {
        core::EventData data;
        core::EventAction action;
        action.id = "a";
        action.type = "test.mark";
        action.parameters.emplace("mark", core::literal(std::int64_t{n}));
        data.actions.push_back(action);
        data.reentry = core::ReentryPolicy::parallel;
        if (!registry.find(make_id(n))) {
            REQUIRE(registry.register_asset(std::make_shared<core::EventDefinition>(
                metadata(make_id(n), core::AssetKind::event_definition), data)));
        }
        return {core::DefinitionScope::asset, make_id(n)};
    }

    core::TriggerData trigger(C category, std::uint8_t mark,
                              core::TriggerPolicy policy = core::TriggerPolicy::repeatable) {
        core::TriggerData data;
        data.category = category;
        data.policy = policy;
        data.event = event(mark);
        return data;
    }

    AssetId add(core::TriggerData data, core::RuntimeOwner owner = {make_id(201), {}}) {
        const auto id = triggers.add(std::move(data), std::move(owner));
        REQUIRE(id);
        return id.value();
    }

    std::vector<std::int64_t> send(const engine::DomainNotification& notification) {
        ran.clear();
        events.publish(notification);
        REQUIRE(events.update({}));
        return ran;
    }
};

using Marks = std::vector<std::int64_t>;

engine::GameplayNotification happened(C category, AssetId actor = {},
                                      engine::EventPayload fields = {}) {
    return {category, actor, std::move(fields)};
}

} // namespace

TEST_CASE("Triggers fire for every gameplay and owner notification family", "[trigger]") {
    Game game;
    const engine::ReputationChange change{game.actor, make_id(202), 0, 10, "low", "high"};
    const engine::QuestRef quest{make_id(203), make_id(204), game.actor,
                                 core::QuestStatus::available, core::QuestStatus::active};
    std::vector<engine::DomainNotification> all{
        engine::ReputationValueChanged{change},
        engine::ReputationLevelChanged{change},
        engine::ReputationThresholdCrossed{change, 5, "high", true},
        engine::QuestAvailable{quest},
        engine::QuestActivated{quest},
        engine::QuestProgressed{quest, "s", "o", 0, 1},
        engine::QuestObjectiveCompleted{quest, "s", "o"},
        engine::QuestStepCompleted{quest, "s"},
        engine::QuestCompleted{quest},
        engine::QuestFailed{quest},
        engine::QuestAbandoned{quest}};
    const std::vector<C> owned{
        C::reputation_value_changed, C::reputation_level_changed,
        C::reputation_threshold_crossed, C::quest_available, C::quest_activated,
        C::quest_progressed, C::quest_objective_completed, C::quest_step_completed,
        C::quest_completed, C::quest_failed, C::quest_abandoned};
    std::vector<C> categories = owned;
    for (const auto category :
         {C::area_entered, C::area_exited, C::object_interacted, C::container_opened,
          C::item_collected, C::item_used, C::entity_defeated, C::location_reached,
          C::timer_expired, C::dialogue_completed, C::event_completed, C::game_started,
          C::map_loaded, C::variable_changed}) {
        categories.push_back(category);
        all.push_back(happened(category));
    }
    for (std::size_t i = 0; i < categories.size(); ++i) {
        // One-shot, so event_completed does not start itself forever.
        game.add(game.trigger(categories[i], static_cast<std::uint8_t>(i + 1),
                              core::TriggerPolicy::once));
    }
    // event_completed also follows the first event, so only check membership.
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (categories[i] == C::event_completed) continue;
        const auto marks = game.send(all[i]);
        CHECK(std::count(marks.begin(), marks.end(), static_cast<std::int64_t>(i + 1)) == 1);
    }
    CHECK(game.errors.empty());
}

TEST_CASE("Completed events fire event_completed triggers", "[trigger]") {
    Game game;
    game.add(game.trigger(C::game_started, 1));
    auto after = game.trigger(C::event_completed, 2);
    after.match.emplace("event_id", core::literal(make_id(1)));
    game.add(after);
    CHECK(game.send(happened(C::game_started)) == Marks{1, 2});
}

TEST_CASE("Actor, source and field filters and conditions must all hold", "[trigger]") {
    Game game;
    auto data = game.trigger(C::item_used, 1);
    data.actor = game.actor;
    data.source = make_id(210);
    data.match.emplace("item_id", core::literal(make_id(211)));
    core::Condition open;
    open.type = core::ConditionType::world;
    open.key = "open";
    data.condition = open;
    game.add(data);

    const auto used = [&](AssetId actor, std::uint8_t source, std::uint8_t item) {
        return game.send(happened(C::item_used, actor,
                                  {{"source_id", make_id(source)}, {"item_id", make_id(item)}}));
    };
    CHECK(used(game.actor, 210, 211) == Marks{1});
    CHECK(used(make_id(9), 210, 211).empty());
    CHECK(used(game.actor, 9, 211).empty());
    CHECK(used(game.actor, 210, 9).empty());
    game.context.open = false;
    CHECK(used(game.actor, 210, 211).empty());
}

TEST_CASE("One-shot, enable, disable, remove and dispatch order", "[trigger]") {
    Game game;
    const auto asset = [&](std::uint8_t id, std::uint8_t mark) {
        REQUIRE(game.registry.register_asset(std::make_shared<core::TriggerDefinition>(
            metadata(make_id(id), core::AssetKind::trigger_definition),
            game.trigger(C::map_loaded, mark))));
    };
    asset(102, 2);
    asset(101, 1);
    const auto once =
        game.add(game.trigger(C::map_loaded, 3, core::TriggerPolicy::once));
    const auto repeat = game.add(game.trigger(C::map_loaded, 4));
    const auto loaded = happened(C::map_loaded);

    CHECK(game.send(loaded) == Marks{1, 2, 3, 4});
    CHECK(game.triggers.spent(once));
    CHECK(game.send(loaded) == Marks{1, 2, 4});
    REQUIRE(game.triggers.set_enabled(make_id(101), false));
    REQUIRE(game.triggers.set_enabled(once, true));
    CHECK(game.send(loaded) == Marks{2, 4});
    CHECK(game.triggers.remove(repeat));
    CHECK_FALSE(game.triggers.remove(make_id(102)));
    CHECK(game.send(loaded) == Marks{2});
}

TEST_CASE("A one-shot trigger whose event cannot be queued is not spent", "[trigger]") {
    Game game;
    auto data = game.trigger(C::game_started, 1, core::TriggerPolicy::once);
    core::EventData skipping;
    skipping.reentry = core::ReentryPolicy::skip;
    core::EventAction action;
    action.id = "a";
    action.type = "test.mark";
    action.parameters.emplace("mark", core::literal(std::int64_t{5}));
    action.delay_ms = 10;
    skipping.actions.push_back(action);
    REQUIRE(game.registry.register_asset(std::make_shared<core::EventDefinition>(
        metadata(make_id(5), core::AssetKind::event_definition), skipping)));
    data.event = {core::DefinitionScope::asset, make_id(5)};
    const auto id = game.add(data);
    REQUIRE(game.events.start({data.event, {}, {}}));
    game.send(happened(C::game_started));
    CHECK_FALSE(game.triggers.spent(id));
}

TEST_CASE("Owned triggers fire on the ending notification and are then removed", "[trigger]") {
    Game game;
    const auto quest = make_id(203);
    const engine::QuestRef ref{quest, {}, game.actor, core::QuestStatus::active,
                               core::QuestStatus::completed};
    game.add(game.trigger(C::quest_step_completed, 1), {quest, "s"});
    game.add(game.trigger(C::quest_completed, 2), {quest, {}});
    CHECK(game.send(engine::QuestStepCompleted{ref, "s"}) == Marks{1});
    CHECK(game.events.runtime_definitions().triggers.size() == 1);
    CHECK(game.send(engine::QuestCompleted{ref}) == Marks{2});
    CHECK(game.events.runtime_definitions().triggers.empty());
}

TEST_CASE("Events create triggers owned by a quest step", "[trigger]") {
    Game game;
    core::EventData data;
    core::EventAction action;
    action.id = "a";
    action.type = "trigger.create";
    const auto document =
        core::serialize_trigger_data(game.trigger(C::area_entered, 1));
    REQUIRE(document);
    action.parameters.emplace("trigger", core::Operand{core::ValueType::trigger,
                                                       core::ValueSource::literal,
                                                       core::Document{document.value()}, {}});
    action.parameters.emplace("owner", core::literal(make_id(203)));
    action.parameters.emplace("step", core::literal(std::string("s")));
    data.actions.push_back(action);
    REQUIRE(game.registry.register_asset(std::make_shared<core::EventDefinition>(
        metadata(make_id(6), core::AssetKind::event_definition), data)));
    REQUIRE(game.events.start({{core::DefinitionScope::asset, make_id(6)}, game.actor, {}}));
    REQUIRE(game.events.update({}));
    const auto& created = game.events.runtime_definitions().triggers;
    REQUIRE(created.size() == 1);
    CHECK(created[0].owner == core::RuntimeOwner{make_id(203), "s"});
    CHECK(game.send(happened(C::area_entered)) == Marks{1});
}

TEST_CASE("Saved trigger state round trips and session state does not", "[trigger]") {
    Game game;
    REQUIRE(game.registry.register_asset(std::make_shared<core::TriggerDefinition>(
        metadata(make_id(101), core::AssetKind::trigger_definition),
        game.trigger(C::map_loaded, 1))));
    const auto once =
        game.add(game.trigger(C::map_loaded, 2, core::TriggerPolicy::once));
    auto session = game.trigger(C::map_loaded, 3, core::TriggerPolicy::once);
    session.persistence = core::TriggerPersistence::session;
    const auto temporary = game.add(session);
    REQUIRE(game.triggers.set_enabled(make_id(101), false));
    CHECK(game.send(happened(C::map_loaded)) == Marks{2, 3});

    const auto saved = game.triggers.serialize();
    REQUIRE(saved);
    REQUIRE(game.triggers.set_enabled(make_id(101), true));
    REQUIRE(game.triggers.load(saved.value()));
    CHECK(game.triggers.spent(once));
    CHECK_FALSE(game.triggers.spent(temporary));
    CHECK(game.events.runtime_definitions().triggers.size() == 1);
    CHECK(game.send(happened(C::map_loaded)).empty());

    CHECK_FALSE(game.triggers.load("{}"));
    CHECK(game.triggers.spent(once));
}

TEST_CASE("Malformed gameplay notifications are refused", "[trigger]") {
    Game game;
    game.add(game.trigger(C::quest_completed, 1));
    game.add(game.trigger(C::map_loaded, 2));
    CHECK(game.send(happened(C::quest_completed)).empty());
    CHECK(game.send(happened(C::map_loaded, {}, {{"map_id", std::int64_t{1}}})).empty());
    CHECK(game.errors.size() == 2);
}

TEST_CASE("Tile interactions dispatch as object_interacted", "[trigger]") {
    Game game;
    const auto asset = [&](std::uint8_t id, core::AssetKind kind,
                           std::vector<core::AssetDependency> needs = {}) {
        auto data = metadata(make_id(id), kind);
        data.dependencies = std::move(needs);
        return data;
    };
    REQUIRE(game.registry.register_asset(std::make_shared<core::EquipmentLayout>(
        asset(220, core::AssetKind::equipment_layout),
        core::EquipmentLayoutData{{"hand"}, {"weapon"}})));
    core::CharacterData character;
    character.interactions = {"read"};
    REQUIRE(game.registry.register_asset(std::make_shared<core::CharacterDefinition>(
        asset(221, core::AssetKind::character_definition, {{make_id(220), "layout"}}),
        character)));
    auto hero = engine::Character::create(game.registry, make_id(221));
    REQUIRE(hero);
    core::TileData data;
    data.interaction = core::TileInteraction{"read", 16.0F};
    const core::TileDefinition sign{metadata(make_id(222), core::AssetKind::tile), data};

    CHECK_FALSE(engine::interact_with_tile(sign, *hero.value(), {0, 0}, {17, 0}));
    const auto used = engine::interact_with_tile(sign, *hero.value(), {0, 0}, {16, 0});
    REQUIRE(used);
    auto trigger = game.trigger(C::object_interacted, 1);
    trigger.source = make_id(222);
    trigger.actor = hero.value()->instance_id();
    trigger.match.emplace("key", core::literal(std::string("read")));
    game.add(trigger);
    CHECK(game.send(used.value()) == Marks{1});
}

TEST_CASE("Crafting notifications fire triggers", "[trigger][crafting]") {
    Game game;
    auto made = game.trigger(C::item_crafted, 1);
    made.match.emplace("recipe_id", core::literal(make_id(220)));
    game.add(made);
    auto failed = game.trigger(C::crafting_failed, 2);
    failed.match.emplace("reason", core::literal(std::string("crafting.missing")));
    game.add(failed);
    CHECK(game.send(engine::ItemCrafted{game.actor, make_id(220)}) == Marks{1});
    CHECK(game.send(engine::CraftingFailed{game.actor, make_id(220), "crafting.missing"}) ==
          Marks{2});
    CHECK(game.errors.empty());
}
