#include <retroforge/engine/player_manager.hpp>

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>

using namespace retroforge::core;
using namespace retroforge::engine;

namespace {

AssetMetadata metadata(AssetKind kind, std::vector<AssetDependency> dependencies = {})
{
    AssetMetadata info;
    info.id = AssetId::generate().value();
    info.kind = kind;
    info.display_name = "test";
    info.dependencies = std::move(dependencies);
    return info;
}

struct Fixture {
    AssetRegistry registry;
    AssetId layout = add(std::make_shared<const EquipmentLayout>(
        metadata(AssetKind::equipment_layout), EquipmentLayoutData{{"hand"}, {"weapon"}}));
    CharacterData data{{{"strength", 5}}, 20, movement_capability::walk, {"talk"},
                       "follower",        4,  50};
    AssetId definition = add(std::make_shared<const CharacterDefinition>(
        metadata(AssetKind::character_definition, {{layout, "layout"}}), data));
    std::unique_ptr<Character> first = make();
    std::unique_ptr<Character> second = make();

    AssetId add(std::shared_ptr<const AssetDefinition> asset)
    {
        REQUIRE(registry.register_asset(asset));
        return asset->id();
    }

    std::unique_ptr<Character> make()
    {
        auto made = Character::create(registry, definition);
        REQUIRE(made);
        return std::move(made.value());
    }
};

} // namespace

TEST_CASE("One player switches between characters with follow and stay", "[player]")
{
    Fixture f;
    PlayerManager players{PlayerRequirement::two_characters};
    REQUIRE(players.add_character(*f.first));
    const auto one = players.add_player(7);
    REQUIRE(one);
    REQUIRE_FALSE(players.ready());
    REQUIRE_FALSE(players.switch_character(one.value()));
    REQUIRE(players.add_character(*f.second));
    REQUIRE(players.ready());
    REQUIRE_FALSE(players.add_character(*f.second));
    REQUIRE(players.input_player(one.value()) == InputPlayerId{7});

    REQUIRE(players.character_of(one.value()) == f.first.get());
    REQUIRE(f.first->control() == CharacterControl::human);
    REQUIRE(f.second->control() == CharacterControl::ai);
    REQUIRE(f.second->ai_state().mode == CharacterAiMode::follow);
    REQUIRE(f.second->ai_state().follow_target == f.first->instance_id());

    REQUIRE(players.switch_character(one.value()));
    REQUIRE(players.character_of(one.value()) == f.second.get());
    REQUIRE(f.second->ai_state().mode == CharacterAiMode::idle);
    REQUIRE(f.first->ai_state().follow_target == f.second->instance_id());

    REQUIRE(players.set_companion(f.first->instance_id(), {CharacterAiMode::stay, {}}));
    REQUIRE(f.first->ai_state().mode == CharacterAiMode::stay);
    // The setting returns when the character is left again.
    REQUIRE(players.switch_character(one.value()));
    REQUIRE(players.switch_character(one.value()));
    REQUIRE(f.first->ai_state().mode == CharacterAiMode::stay);
    REQUIRE(players.set_companion(f.first->instance_id(), {}));
    REQUIRE(f.first->ai_state().mode == CharacterAiMode::follow);

    REQUIRE_FALSE(players.set_companion(f.first->instance_id(),
                                        {CharacterAiMode::follow, f.first->instance_id()}));
    REQUIRE_FALSE(players.set_companion(f.first->instance_id(), {CharacterAiMode::idle, {}}));
    REQUIRE_FALSE(players.set_companion(
        f.first->instance_id(), {CharacterAiMode::stay, f.second->instance_id()}));
}

TEST_CASE("A second player joins and leaves without resetting state", "[player]")
{
    Fixture f;
    PlayerManager players{PlayerRequirement::two_characters};
    REQUIRE(players.add_character(*f.first));
    REQUIRE(players.add_character(*f.second));
    REQUIRE(f.second->set_health(3));
    REQUIRE(f.second->set_statistic("strength", 9));
    const auto before = f.second->serialize();
    REQUIRE(before);

    const auto one = players.add_player(1);
    REQUIRE(one);
    REQUIRE_FALSE(players.add_player(1));
    const auto two = players.add_player(2);
    REQUIRE(two);
    REQUIRE_FALSE(players.add_player(3));
    REQUIRE(players.character_of(two.value()) == f.second.get());
    REQUIRE(f.second->control() == CharacterControl::human);
    REQUIRE_FALSE(players.switch_character(two.value()));
    REQUIRE_FALSE(players.assign(two.value(), f.first->instance_id()));

    REQUIRE(players.remove_player(two.value()));
    REQUIRE_FALSE(players.remove_player(two.value()));
    REQUIRE(f.second->control() == CharacterControl::ai);
    REQUIRE(f.second->ai_state().follow_target == f.first->instance_id());
    REQUIRE(players.ready());

    const auto again = players.add_player(2);
    REQUIRE(again);
    REQUIRE(players.character_of(again.value()) == f.second.get());
    REQUIRE(f.second->health() == 3);
    REQUIRE(f.second->base_statistics().at("strength") == 9);
    REQUIRE(players.remove_player(again.value()));
    REQUIRE(players.remove_player(one.value()));
    REQUIRE(f.first->ai_state().mode == CharacterAiMode::stay);
}

TEST_CASE("Unavailable and scripted characters are not taken over", "[player]")
{
    Fixture f;
    PlayerManager players{PlayerRequirement::single_player};
    f.second->set_available(false);
    f.second->set_control(CharacterControl::scripted);
    REQUIRE(players.add_character(*f.first));
    REQUIRE(players.add_character(*f.second));
    const auto one = players.add_player(1);
    REQUIRE(one);
    REQUIRE(players.ready());
    const auto two = players.add_player(2);
    REQUIRE(two);
    REQUIRE(players.character_of(two.value()) == nullptr);
    REQUIRE_FALSE(players.assign(two.value(), f.second->instance_id()));
    REQUIRE(f.second->control() == CharacterControl::scripted);
}

TEST_CASE("A follower moves toward its target and stops nearby", "[player]")
{
    Fixture f;
    PlayerManager players{PlayerRequirement::single_player};
    REQUIRE(players.add_character(*f.first));
    REQUIRE(players.add_character(*f.second));
    REQUIRE(players.add_player(1));

    std::map<AssetId, Vec2f> positions{{f.first->instance_id(), {100, 0}},
                                       {f.second->instance_id(), {0, 0}}};
    CompanionController controller{[&](const AssetId& id) -> std::optional<Vec2f> {
        return positions.at(id);
    }};
    auto command = control_character(*f.second, controller);
    REQUIRE(command);
    REQUIRE(command.value().direction.x == 1.0F);
    REQUIRE(command.value().direction.y == 0.0F);
    REQUIRE_FALSE(control_character(*f.first, controller));

    positions[f.second->instance_id()] = {90, 0};
    REQUIRE(controller.command(*f.second).direction.x == 0.0F);
    positions[f.second->instance_id()] = {0, 0};
    REQUIRE(players.set_companion(f.second->instance_id(), {CharacterAiMode::stay, {}}));
    REQUIRE(controller.command(*f.second).direction.x == 0.0F);
}

TEST_CASE("Tab and gamepad north request a character switch", "[player]")
{
    for (const auto control :
         {Control::of(Key::tab), Control::of(GamepadButton::north)}) {
        InputState input;
        input.control_down(1, control);
        REQUIRE(input.pressed(Action::switch_character));
    }
}
