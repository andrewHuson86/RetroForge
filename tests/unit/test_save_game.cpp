#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/filesystem.hpp>
#include <retroforge/engine/save_game.hpp>

#include <nlohmann/json.hpp>

#include <filesystem>

using namespace retroforge;
using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

using Json = nlohmann::ordered_json;

AssetMetadata metadata(AssetKind kind, std::vector<AssetDependency> dependencies = {}) {
    AssetMetadata info;
    info.id = AssetId::generate().value();
    info.kind = kind;
    info.display_name = "test";
    info.dependencies = std::move(dependencies);
    return info;
}

struct Assets {
    AssetRegistry registry;
    AssetId coin, hero, chest, piece, gold, guild, event;

    Assets() {
        const auto layout = add(std::make_shared<const EquipmentLayout>(
            metadata(AssetKind::equipment_layout), EquipmentLayoutData{{"hand"}, {"weapon"}}));
        ItemData item;
        item.stack_limit = 99;
        coin = add(std::make_shared<const ItemDefinition>(
            metadata(AssetKind::item_definition), item));
        hero = add(std::make_shared<const CharacterDefinition>(
            metadata(AssetKind::character_definition, {{layout, "layout"}}), CharacterData{}));
        ContainerData box;
        box.contents = {{"coins", 8}};
        chest = add(std::make_shared<const ContainerDefinition>(
            metadata(AssetKind::container_definition, {{coin, "content.coins"}}), box));

        CurrencyData money;
        money.denominations = {{"gold", 1}};
        gold = add(std::make_shared<const CurrencyDefinition>(
            metadata(AssetKind::currency_definition), money));
        ReputationData standing;
        standing.minimum = 0;
        standing.maximum = 100;
        standing.levels = {{"any", "Any", 0, 100}};
        guild = add(std::make_shared<const ReputationDefinition>(
            metadata(AssetKind::reputation_definition), standing));
        EventData noop;
        EventAction action;
        action.id = "a";
        action.type = "test.noop";
        noop.actions = {action};
        event = add(std::make_shared<const EventDefinition>(
            metadata(AssetKind::event_definition), noop));

        TileData wall;
        wall.collision.shape = TileCollisionShape::solid;
        const auto tile = add(std::make_shared<const TileDefinition>(
            metadata(AssetKind::tile, {{AssetId::generate().value(), "sprite"}}), wall));
        const auto object = AssetId::generate().value();
        MapPieceData room;
        room.map.size = {2, 1};
        room.map.layers = {{"walls", TileLayer::ground, true, true, {1, 0}}};
        room.map.objects = {{"crate", object, {16, 0}}, {"lamp", object, {24, 0}}};
        room.entry_points = {{"door", {20, 8}}};
        piece = add(std::make_shared<const MapPieceDefinition>(
            metadata(AssetKind::map_piece, {{tile, "tile"}, {object, "object"}}), room));
    }

    AssetId add(std::shared_ptr<const AssetDefinition> asset) {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }
};

class Context final : public IEventContext {
public:
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return false; }
    std::optional<EventValue> game_variable(const AssetId&, const std::string&) const override {
        return std::nullopt;
    }
};

// One running game: its own stores and world over shared assets.
struct Game {
    Context context;
    ReputationStore reputation;
    QuestLog quests;
    EventInterpreter events;
    TriggerSystem triggers;
    ProgressionStore progression;
    SkillStore skills;
    EffectStore effects;
    SpellStore spells;
    EntityManager entities;
    ComponentManager components{entities};
    CollisionSystem collisions{entities, components};
    MovementSystem movement{entities, components, collisions};
    World world{entities, components, movement};
    Wallet wallet;
    AssetId owner;
    EntityId player;

    explicit Game(Assets& assets)
        : reputation(assets.registry), quests(assets.registry, context, reputation),
          events(assets.registry, context, reputation, quests),
          triggers(assets.registry, events), progression(assets.registry), skills(assets.registry, progression), effects(assets.registry),
          spells(assets.registry, skills, effects),
          wallet(assets.registry) {
        owner.bytes[15] = 1;
        REQUIRE(register_built_in_components(components));
        REQUIRE(events.register_action("test.noop", ActionSchema{}, [](const ActionCall&) {
            return ActionResult::success(std::nullopt);
        }));
        WorldData data;
        data.pieces = {{"hall", assets.piece, {0, 0}}, {"cave", assets.piece, {32, 0}}};
        data.objects = {{"hall_crate", "hall", "crate"}, {"hall_lamp", "hall", "lamp"}};
        REQUIRE(world.open(data, assets.registry));
        player = entities.create({"player", std::nullopt});
        REQUIRE(components.attach<TransformComponent>(player));
    }

    SaveStores stores() {
        SaveStores result{events, triggers, reputation, quests};
        result.progression = &progression;
        result.skills = &skills;
        result.spells = &spells;
        result.effects = &effects;
        result.world = &world;
        result.wallets = {{owner, &wallet}};
        return result;
    }
};

// A game that has been played: moved, looted, changed and with two characters.
struct Played {
    Assets assets;
    Game game{assets};
    std::unique_ptr<Character> first, second;
    std::unique_ptr<Container> chest;
    SaveContents contents;

    Played() {
        first = std::move(Character::create(assets.registry, assets.hero).value());
        second = std::move(Character::create(assets.registry, assets.hero).value());
        chest = std::move(Container::create(assets.registry, assets.chest).value());
        REQUIRE(first->set_statistic("strength", 12));
        REQUIRE(first->set_health(0));
        REQUIRE(chest->open());
        REQUIRE(chest->take(second->inventory(),
                            chest->contents().stacks().front().instance_id, 3));

        REQUIRE(game.world.enter(game.player, "hall", "door"));
        const auto lamp = game.world.find_object("hall_lamp");
        REQUIRE(lamp);
        REQUIRE(game.entities.destroy(lamp.value()));
        const auto crate = game.world.find_object("hall_crate");
        REQUIRE(crate);
        game.components.find<TransformComponent>(crate.value())->position = {5.5F, 6.0F};
        REQUIRE(game.world.enter(game.player, "cave", "door"));

        PlayerManager players{PlayerRequirement::two_characters};
        REQUIRE(players.add_character(*first));
        REQUIRE(players.add_character(*second));
        const auto one = players.add_player(1);
        const auto two = players.add_player(2);
        REQUIRE(one);
        REQUIRE(two);

        contents.characters = {first.get(), second.get()};
        contents.containers = {chest.get()};
        contents.extras.positions[first->instance_id()] = {"cave", {52.0F, 8.0F}};
        contents.extras.variables[{AssetId{}, "door_open"}] = true;
        contents.extras.variables[{first->instance_id(), "visits"}] = std::int64_t{3};
        contents.extras.variables[{AssetId{}, "note"}] = Document{R"({"a":1})"};
        contents.extras.settings = R"({"volume":"low"})";
        contents.extras.players = players.state();
    }

    std::string save() {
        const auto text = write_save(game.stores(), contents);
        REQUIRE(text);
        return text.value();
    }
};

template <typename Value>
std::string code(const Result<Value>& result) {
    return result ? std::string{} : result.error().code;
}

} // namespace

TEST_CASE("a saved game reloads from a file into a new game", "[save]") {
    Played played;
    const auto path = std::filesystem::temp_directory_path() /
                      ("retroforge-save-" + AssetId::generate().value().to_string() + ".json");
    REQUIRE(save_game(path, played.game.stores(), played.contents));

    Game fresh{played.assets};
    auto loaded = load_game(path, played.assets.registry, fresh.stores());
    std::filesystem::remove(path);
    REQUIRE(loaded);
    LoadedGame& game = loaded.value();

    REQUIRE(game.characters.size() == 2);
    CHECK(game.characters[0]->serialize().value() == played.first->serialize().value());
    CHECK(game.characters[1]->inventory().count(played.assets.coin) == 3);
    REQUIRE(game.containers.size() == 1);
    CHECK(game.containers[0]->serialize().value() == played.chest->serialize().value());
    CHECK(game.extras.positions.at(played.first->instance_id()).position ==
          Vec2f{52.0F, 8.0F});
    CHECK(game.extras.variables == played.contents.extras.variables);
    CHECK(game.extras.settings == played.contents.extras.settings);

    CHECK(fresh.world.current_instance() == "cave");
    CHECK_FALSE(fresh.world.find_object("hall_lamp"));
    const auto crate = fresh.world.find_object("hall_crate");
    REQUIRE(crate);
    CHECK_FALSE(fresh.entities.find(crate.value())->active);
    CHECK(fresh.components.find<TransformComponent>(crate.value())->position ==
          Vec2f{5.5F, 6.0F});
    REQUIRE(fresh.world.enter(fresh.player, "hall", "door"));
    CHECK(fresh.entities.find(crate.value())->active);

    PlayerManager players{PlayerRequirement::two_characters};
    REQUIRE(players.add_character(*game.characters[1]));
    REQUIRE(players.add_character(*game.characters[0]));
    const auto one = players.add_player(7);
    REQUIRE(players.add_player(8));
    REQUIRE(players.restore(game.extras.players));
    CHECK(players.character_of(one.value()) == game.characters[0].get());
}

TEST_CASE("event, trigger, reputation and wallet state survive a save", "[save]") {
    Played played;
    const AssetId actor = played.first->instance_id();
    TriggerData data;
    data.category = TriggerCategory::game_started;
    data.event = {DefinitionScope::asset, played.assets.event};
    const auto trigger = played.game.triggers.add(data, {actor, {}});
    REQUIRE(trigger);
    REQUIRE(played.game.triggers.set_enabled(trigger.value(), false));
    REQUIRE(played.game.reputation.set(actor, played.assets.guild, 40));
    REQUIRE(played.game.wallet.add(played.assets.gold, 250));
    QuestObjective talk;
    talk.id = "talk";
    talk.key = "elder";
    talk.count = 3;
    QuestStep step;
    step.id = "start";
    step.objectives = {talk};
    step.final = true;
    QuestData errand;
    errand.name = "Errand";
    errand.steps = {step};
    const auto quest = played.game.quests.create_runtime(actor, errand);
    REQUIRE(quest);
    REQUIRE(played.game.quests.activate(quest.value()));
    REQUIRE(played.game.quests.progress(quest.value(), "talk", 2));

    Game fresh{played.assets};
    REQUIRE(read_save(played.assets.registry, fresh.stores(), played.save()));
    CHECK(fresh.events.runtime_definitions() == played.game.events.runtime_definitions());
    CHECK(fresh.triggers.serialize().value() == played.game.triggers.serialize().value());
    CHECK(fresh.reputation.value(actor, played.assets.guild).value() == 40);
    CHECK(fresh.wallet.balance(played.assets.gold) == 250);
    CHECK(fresh.quests.data(quest.value()).value() == errand);
    CHECK(fresh.quests.serialize().value() == played.game.quests.serialize().value());
}

TEST_CASE("damaged and unknown saves are refused without changes", "[save]") {
    Played played;
    const std::string saved = played.save();
    Game fresh{played.assets};
    const auto read = [&](const std::string& text) {
        return code(read_save(played.assets.registry, fresh.stores(), text));
    };
    CHECK(read("") == "save.corrupted");
    CHECK(read(saved.substr(0, saved.size() / 2)) == "save.corrupted");
    CHECK(read(std::string(200000, '[')) == "save.corrupted");

    auto edited = Json::parse(saved);
    edited["payload"]["settings"]["volume"] = "high";
    CHECK(read(edited.dump()) == "save.corrupted");

    auto newer = Json::parse(saved);
    newer["version"] = save_format_version + 1;
    CHECK(read(newer.dump()) == "save.unsupported_version");

    auto older = Json::parse(saved);
    older["version"] = 0;
    CHECK(read(older.dump()) == "save.no_migration");
    CHECK(fresh.world.current_instance().empty());

    SaveMigrations migrations;
    REQUIRE(migrations.add(0, [](std::string_view payload) {
        return Result<std::string>::success(std::string{payload});
    }));
    CHECK_FALSE(migrations.add(0, {}));
    CHECK_FALSE(migrations.add(save_format_version, [](std::string_view payload) {
        return Result<std::string>::success(std::string{payload});
    }));
    CHECK(read_save(played.assets.registry, fresh.stores(), older.dump(), migrations));
    CHECK(fresh.world.current_instance() == "cave");
}

TEST_CASE("a save that does not fit the game changes no store", "[save]") {
    Played played;
    const std::string saved = played.save();
    Game fresh{played.assets};

    auto stores = fresh.stores();
    stores.progression = nullptr;
    CHECK(code(read_save(played.assets.registry, stores, saved)) == "save.mismatch");

    // A bad wallet is found after other stores have loaded; they are put back.
    REQUIRE(played.game.reputation.set(played.first->instance_id(), played.assets.guild, 40));
    const auto reputation = fresh.reputation.serialize().value();
    auto bad = Json::parse(write_save(played.game.stores(), played.contents).value());
    bad["payload"]["wallets"].begin().value() = Json::object();
    // Recompute the checksum so only the wallet is wrong.
    std::uint64_t hash = 14695981039346656037ULL;
    for (const char c : bad["payload"].dump()) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
    }
    std::string hex(16, '0');
    for (std::size_t i = 16; i-- > 0; hash >>= 4U) hex[i] = "0123456789abcdef"[hash & 15U];
    bad["checksum"] = hex;
    const auto failed = read_save(played.assets.registry, fresh.stores(), bad.dump());
    REQUIRE_FALSE(failed);
    CHECK(failed.error().code != "save.corrupted");
    CHECK(failed.error().code != "save.rollback_failed");
    CHECK(fresh.reputation.serialize().value() == reputation);
    CHECK(fresh.world.current_instance().empty());
}

TEST_CASE("saving waits for events and keeps the old file on failure", "[save]") {
    Played played;
    const auto path = std::filesystem::temp_directory_path() /
                      ("retroforge-save-" + AssetId::generate().value().to_string() + ".json");
    REQUIRE(save_game(path, played.game.stores(), played.contents));
    const auto before = FileSystem::read_text_file(path).value();

    played.game.events.publish(GameplayNotification{});
    REQUIRE_FALSE(played.game.events.idle());
    CHECK(code(save_game(path, played.game.stores(), played.contents)) == "save.busy");
    CHECK(code(load_game(path, played.assets.registry, played.game.stores())) == "save.busy");
    CHECK(FileSystem::read_text_file(path).value() == before);
    std::filesystem::remove(path);
    CHECK_FALSE(load_game(path, played.assets.registry, played.game.stores()));
}
