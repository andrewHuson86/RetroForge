// Phase 16.2: inventory and equipment screens, using the shipped layout.
#include <retroforge/engine/input_system.hpp>
#include <retroforge/engine/inventory_ui.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/progression.hpp>
#include <retroforge/engine/skills.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fstream>
#include <iterator>
#include <memory>

using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

AssetMetadata metadata(AssetKind kind, const char* name,
                       std::vector<AssetDependency> dependencies = {})
{
    AssetMetadata data;
    data.id = AssetId::generate().value();
    data.kind = kind;
    data.display_name = name;
    data.description = std::string{"About "} + name;
    data.dependencies = std::move(dependencies);
    return data;
}

struct Fixture {
    AssetRegistry registry;
    EffectStore effects{registry};
    ProgressionStore progression{registry};
    SkillStore skills{registry, progression};
    SpellStore spells{registry, skills, effects};
    ItemUser user{registry, effects, spells};
    Ui ui;
    std::unique_ptr<Character> hero;
    std::unique_ptr<Container> chest;
    std::unique_ptr<InventoryUi> screens;
    AssetId apple, sword, armor, key;

    Fixture()
    {
        const auto layout = add(std::make_shared<const EquipmentLayout>(
            metadata(AssetKind::equipment_layout, "body"),
            EquipmentLayoutData{{"hand", "chest"}, {"weapon", "armor"}}));
        EffectData vigor;
        vigor.timing = EffectTiming::timed;
        vigor.duration_ms = 1000;
        vigor.modifiers = {{"strength", 1}};
        const auto effect = add(std::make_shared<const EffectDefinition>(
            metadata(AssetKind::effect_definition, "vigor"), vigor));
        const auto item = [&](const char* name, ItemData data) {
            return add(std::make_shared<const ItemDefinition>(
                metadata(AssetKind::item_definition, name), std::move(data)));
        };
        ItemData food;
        food.weight = 2;
        food.stack_limit = 10;
        food.usable = true;
        food.consumable = true;
        food.use = ItemUseData{};
        food.use->effects = {effect};
        apple = item("Apple", food);
        ItemData blade;
        blade.weight = 5;
        blade.equipment = "weapon";
        sword = item("Sword", blade);
        ItemData plate;
        plate.weight = 9;
        plate.equipment = "armor";
        armor = item("Armor", plate);
        ItemData quest;
        quest.quest_item = true;
        key = item("Key", quest);
        const auto wearable = [&](AssetId id, const char* slot, EquipmentStats needs) {
            EquipmentData worn;
            worn.slots = {slot};
            worn.requirements = std::move(needs);
            add(std::make_shared<const EquipmentDefinition>(
                metadata(AssetKind::equipment_definition, "worn",
                         {{id, "item"}, {layout, "layout"}}),
                worn));
        };
        wearable(sword, "hand", {});
        wearable(armor, "chest", {{"strength", 5}});

        CharacterData person;
        person.max_weight = 40;
        hero = std::move(Character::create(registry, add(std::make_shared<const CharacterDefinition>(
            metadata(AssetKind::character_definition, "hero", {{layout, "layout"}}), person)))
            .value());
        chest = std::move(Container::create(registry, add(std::make_shared<const ContainerDefinition>(
            metadata(AssetKind::container_definition, "chest"), ContainerData{}))).value());
        REQUIRE(chest->open());
        REQUIRE(hero->inventory().add(apple, 3));
        REQUIRE(hero->inventory().add(sword, 1));
        REQUIRE(hero->inventory().add(armor, 1));
        REQUIRE(hero->inventory().add(key, 1));

        std::ifstream file(std::string{RETROFORGE_RUNTIME_ASSETS_DIR} + "/demo_ui.json");
        const std::string document{std::istreambuf_iterator<char>(file), {}};
        auto parsed = parse_ui_screens(document);
        REQUIRE(parsed);
        REQUIRE(ui.load(std::move(parsed).value()));
        screens = std::make_unique<InventoryUi>(ui, registry, *hero, &user, chest.get());
        open("inventory");
    }

    AssetId add(std::shared_ptr<const AssetDefinition> asset)
    {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }

    void open(const char* screen)
    {
        REQUIRE(ui.open(screen));
        REQUIRE(screens->refresh());
    }

    // One key press, then release, after any fade has finished.
    void press(Action action)
    {
        ui.update(std::chrono::seconds(1));
        InputSystem input;
        const auto player = input.add_player();
        REQUIRE(input.assign(keyboard_device, player));
        REQUIRE(input.set_context(player, InputContext::menu));
        const Key value = action == Action::confirm ? Key::enter : Key::down;
        input.control_down(keyboard_device, Control::of(value));
        if (const auto event = ui.handle(*input.actions(player))) screens->handle(*event);
        REQUIRE(screens->refresh());
    }

    // Chooses the row of the focused list.
    void choose(int row)
    {
        for (int step = 0; step < row; ++step) press(Action::move_down);
        press(Action::confirm);
    }

    // Moves down to a button and presses it.
    void button(const char* id)
    {
        for (int step = 0; step < 20 && ui.focused() != id; ++step) press(Action::move_down);
        REQUIRE(ui.focused() == id);
        press(Action::confirm);
    }

    // Text shown by an element of the current screen, read back as quads.
    bool shows(const char* id, const std::string& expected)
    {
        ui.update(std::chrono::seconds(1));
        Ui copy = ui;
        REQUIRE(copy.set_text(copy.screen(), id, expected));
        const auto after = copy.quads({320, 180}).value();
        const auto actual = ui.quads({320, 180}).value();
        if (actual.size() != after.size()) return false;
        for (std::size_t i = 0; i < after.size(); ++i) {
            const auto& a = actual[i].destination;
            const auto& b = after[i].destination;
            if (a.x != b.x || a.y != b.y || a.width != b.width || a.height != b.height) return false;
        }
        return true;
    }
};

} // namespace

TEST_CASE("inventory screen shows items, details, weight and capacity", "[inventory_ui]")
{
    Fixture f;
    CHECK(f.shows("detail", "Qty 3  Weight 6"));
    CHECK(f.shows("description", "About Apple"));
    CHECK(f.shows("weight", "Weight 20/40"));
    CHECK(f.shows("capacity", "Stacks 4  Units 6"));
    f.press(Action::move_down);
    CHECK(f.shows("description", "About Sword"));
    REQUIRE(f.hero->inventory().add(f.apple, 1)); // Changed elsewhere.
    REQUIRE(f.screens->refresh());
    CHECK(f.shows("weight", "Weight 22/40"));
}

TEST_CASE("inventory screen uses and drops items", "[inventory_ui]")
{
    Fixture f;
    f.choose(0);
    REQUIRE(f.ui.screen() == "item_actions");
    f.button("use");
    CHECK(f.screens->status() == "Used.");
    CHECK(f.hero->inventory().count(f.apple) == 2);
    CHECK(f.shows("weight", "Weight 18/40"));
    f.button("drop");
    CHECK(f.hero->inventory().count(f.apple) == 1);
    f.button("drop_all");
    CHECK(f.hero->inventory().count(f.apple) == 0);
    CHECK(f.ui.screen() == "inventory");
}

TEST_CASE("inventory and equipment screens equip and unequip", "[inventory_ui]")
{
    Fixture f;
    f.choose(1);
    f.button("equip");
    CHECK(f.screens->status() == "Equipped.");
    CHECK(f.ui.screen() == "inventory");
    REQUIRE(f.hero->equipment().find("hand"));
    CHECK(f.shows("weight", "Weight 15/40"));

    f.button("equipment");
    REQUIRE(f.ui.screen() == "equipment");
    CHECK(f.shows("weight", "Worn weight 5"));
    CHECK(f.shows("description", "About Sword"));
    f.press(Action::confirm);
    CHECK(f.screens->status() == "Unequipped.");
    CHECK(f.hero->equipment().items().empty());
    CHECK(f.hero->inventory().count(f.sword) == 1);
    f.press(Action::confirm); // Now empty.
    CHECK(f.screens->status() != "Unequipped.");
}

TEST_CASE("inventory screens report rejected operations and change nothing", "[inventory_ui]")
{
    Fixture f;
    const auto before = f.hero->inventory().serialize().value();
    const auto reject = [&](int row, const char* action) {
        while (f.ui.is_open()) f.ui.back();
        REQUIRE(f.ui.load({}));
        std::ifstream file(std::string{RETROFORGE_RUNTIME_ASSETS_DIR} + "/demo_ui.json");
        const std::string document{std::istreambuf_iterator<char>(file), {}};
        REQUIRE(f.ui.load(parse_ui_screens(document).value()));
        f.open("inventory");
        f.choose(row);
        f.button(action);
        CHECK(f.ui.screen() == "item_actions");
        CHECK_FALSE(f.screens->status().empty());
        CHECK(f.hero->inventory().serialize().value() == before);
        CHECK(f.hero->equipment().items().empty());
    };
    reject(0, "equip");  // Not equippable.
    reject(1, "use");    // Not usable.
    reject(2, "equip");  // Requirement not met.
    reject(3, "drop");   // Quest item.
    f.chest->close();
    reject(0, "transfer");
}

TEST_CASE("inventory screens transfer to storage and back", "[inventory_ui]")
{
    Fixture f;
    f.choose(0);
    f.button("transfer");
    CHECK(f.screens->status() == "Stored.");
    CHECK(f.chest->contents().count(f.apple) == 3);
    f.button("storage");
    REQUIRE(f.ui.screen() == "storage");

    InventoryLimits limits;
    limits.max_weight = 14; // Exactly what is carried now.
    REQUIRE(f.hero->inventory().set_limits(limits));
    f.press(Action::confirm);
    CHECK(f.screens->status() != "Taken.");
    CHECK(f.chest->contents().count(f.apple) == 3);

    REQUIRE(f.hero->inventory().set_limits({}));
    f.press(Action::confirm);
    CHECK(f.screens->status() == "Taken.");
    CHECK(f.hero->inventory().count(f.apple) == 3);
    CHECK(f.chest->contents().stacks().empty());
}

TEST_CASE("inventory status is cleared when the screens are left", "[inventory_ui]")
{
    Fixture f;
    f.choose(3); // The quest item.
    f.button("drop");
    const auto message = f.screens->status();
    REQUIRE_FALSE(message.empty());

    f.ui.back(); // Still among the inventory screens.
    REQUIRE(f.screens->refresh());
    CHECK(f.screens->status() == message);

    f.ui.close();
    REQUIRE(f.screens->refresh());
    f.open("inventory");
    CHECK(f.screens->status().empty());
}
