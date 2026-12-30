#include <retroforge/engine/camera.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>

using namespace retroforge::core;
using namespace retroforge::engine;
using namespace std::chrono_literals;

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

// Two party characters standing far apart.
struct Party : Fixture {
    PlayerManager players{PlayerRequirement::two_characters};
    std::map<AssetId, Vec2f> at;
    CompanionController::Position position = [this](const AssetId& id) -> std::optional<Vec2f> {
        const auto found = at.find(id);
        return found == at.end() ? std::nullopt : std::optional{found->second};
    };

    Party()
    {
        REQUIRE(players.add_character(*first));
        REQUIRE(players.add_character(*second));
        at[first->instance_id()] = {500, 500};
        at[second->instance_id()] = {1500, 700};
    }

    PlayerId join(InputPlayerId input)
    {
        const auto joined = players.add_player(input);
        REQUIRE(joined);
        return joined.value();
    }
};

} // namespace

TEST_CASE("A camera follows its target inside its bounds", "[camera]")
{
    Camera camera;
    camera.set_size({320, 180});
    camera.update(Vec2f{500, 400}, 16ms);
    REQUIRE((camera.view() == RectI{340, 310, 320, 180}));

    camera.set_bounds(RectI{0, 0, 1000, 100});
    camera.update(Vec2f{10, 400}, 16ms);
    // Held at the left edge, and centred on an axis smaller than the view.
    REQUIRE((camera.view() == RectI{0, -40, 320, 180}));
    camera.update(Vec2f{5000, 0}, 16ms);
    REQUIRE((camera.view() == RectI{680, -40, 320, 180}));

    camera.update(std::nullopt, 16ms);
    REQUIRE((camera.view() == RectI{680, -40, 320, 180}));
}

TEST_CASE("A camera transition moves to a target that may still move", "[camera]")
{
    Camera camera;
    camera.snap({0, 0});
    camera.start_transition(100ms);
    camera.update(Vec2f{100, 0}, 50ms);
    REQUIRE((camera.center() == Vec2f{50, 0}));
    REQUIRE(camera.in_transition());
    camera.update(std::nullopt, 50ms); // Waits for a target.
    REQUIRE((camera.center() == Vec2f{50, 0}));
    camera.update(Vec2f{200, 0}, 50ms);
    REQUIRE((camera.center() == Vec2f{200, 0}));
    REQUIRE_FALSE(camera.in_transition());

    camera.start_transition(100ms);
    camera.start_transition(0ms);
    REQUIRE_FALSE(camera.in_transition());
}

TEST_CASE("Split screen turns on and off with the second player", "[camera]")
{
    Party party;
    SplitScreen screen{{320, 180}};
    screen.update(party.players, party.position, 16ms);
    REQUIRE(screen.views().empty());

    const auto one = party.join(1);
    screen.update(party.players, party.position, 16ms);
    REQUIRE(screen.views().size() == 1);
    REQUIRE((screen.views()[0].area == RectI{0, 0, 320, 180}));
    REQUIRE((screen.views()[0].view == RectI{340, 410, 320, 180}));

    const auto two = party.join(2);
    screen.update(party.players, party.position, 16ms);
    auto views = screen.views();
    REQUIRE(views.size() == 2);
    REQUIRE(views[0].player == one);
    REQUIRE(views[1].player == two);
    REQUIRE((views[0].area == RectI{0, 0, 160, 180}));
    REQUIRE((views[1].area == RectI{160, 0, 160, 180}));
    REQUIRE((views[0].view == RectI{420, 410, 160, 180}));
    REQUIRE((views[1].view == RectI{1420, 610, 160, 180}));

    // One camera moves without the other.
    party.at[party.second->instance_id()] = {1600, 700};
    screen.update(party.players, party.position, 16ms);
    REQUIRE((screen.views()[0].view == views[0].view));
    REQUIRE((screen.views()[1].view == RectI{1520, 610, 160, 180}));

    screen.set_direction(SplitDirection::horizontal);
    screen.update(party.players, party.position, 16ms);
    views = screen.views();
    REQUIRE((views[0].area == RectI{0, 0, 320, 90}));
    REQUIRE((views[1].area == RectI{0, 90, 320, 90}));
    REQUIRE((views[0].view == RectI{340, 455, 320, 90}));

    REQUIRE(party.players.remove_player(one));
    screen.update(party.players, party.position, 16ms);
    REQUIRE(screen.camera(one) == nullptr);
    REQUIRE(screen.views().size() == 1);
    REQUIRE(screen.views()[0].player == two);
    REQUIRE((screen.views()[0].area == RectI{0, 0, 320, 180}));
    REQUIRE((screen.views()[0].view == RectI{1440, 610, 320, 180}));
}

TEST_CASE("Switching characters moves the camera over a transition", "[camera]")
{
    Party party;
    SplitScreen screen{{320, 180}, 100ms};
    screen.set_bounds(RectI{0, 0, 2000, 2000});
    const auto one = party.join(1);
    screen.update(party.players, party.position, 16ms);
    REQUIRE((screen.camera(one)->center() == Vec2f{500, 500}));

    REQUIRE(party.players.switch_character(one));
    screen.update(party.players, party.position, 50ms);
    REQUIRE((screen.camera(one)->center() == Vec2f{1000, 600}));
    screen.update(party.players, party.position, 50ms);
    REQUIRE((screen.camera(one)->center() == Vec2f{1500, 700}));

    // A character that is not in the world leaves the camera where it is.
    party.at.clear();
    screen.update(party.players, party.position, 16ms);
    REQUIRE((screen.camera(one)->center() == Vec2f{1500, 700}));
}

TEST_CASE("Split layouts are configurable and validated", "[camera]")
{
    Party party;
    SplitScreen screen{{320, 180}};
    party.join(1);
    party.join(2);
    screen.update(party.players, party.position, 16ms);

    REQUIRE(screen.set_layout({{{0.0F, 0.0F, 0.75F, 1.0F}, {0.75F, 0.0F, 0.25F, 1.0F}}}));
    REQUIRE((screen.views()[0].area == RectI{0, 0, 240, 180}));
    REQUIRE((screen.views()[1].area == RectI{240, 0, 80, 180}));
    REQUIRE(screen.views()[1].view.width == 80);

    const RectF whole{0, 0, 1, 1};
    const RectF half{0, 0, 0.5F, 1};
    const auto overlapping = screen.set_layout({whole, half});
    REQUIRE_FALSE(overlapping);
    REQUIRE(overlapping.error().code == "camera.invalid_layout");
    REQUIRE_FALSE(screen.set_layout({half, RectF{0.75F, 0, 0.5F, 1}}));
    REQUIRE_FALSE(screen.set_layout({half, RectF{0.5F, 0, 0.001F, 1}}));
    REQUIRE((screen.views()[0].area == RectI{0, 0, 240, 180}));
}

TEST_CASE("The renderer offsets and clips each view", "[camera][renderer]")
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    WindowSystem window;
    REQUIRE(window.initialize({"test", 320, 180, false, false}));
    PixelArtRenderer renderer;
    REQUIRE_FALSE(renderer.set_view({0, 0, 1, 1}));
    REQUIRE(renderer.initialize(window));
    REQUIRE(renderer.begin_frame());
    REQUIRE_FALSE(renderer.set_view({0, 0, 0, 180}));

    // The same oversized world rectangle, drawn once per view.
    REQUIRE(renderer.set_view({0, 0, 160, 180}));
    REQUIRE(renderer.draw_rectangle({-50, 20, 1000, 10}, {255, 0, 0, 255}));
    REQUIRE(renderer.set_view({160, 0, 160, 180}));
    REQUIRE(renderer.draw_rectangle({10, 40, 1000, 10}, {0, 255, 0, 255}));
    renderer.reset_view();
    REQUIRE(renderer.draw_rectangle({0, 100, 320, 10}, {0, 0, 255, 255}, 1));
    REQUIRE(renderer.present());

    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    REQUIRE(count == 1);
    SDL_Surface* frame = SDL_RenderReadPixels(SDL_GetRenderer(windows[0]), nullptr);
    SDL_free(windows);
    REQUIRE(frame != nullptr);
    const auto pixel = [frame](int x, int y) {
        Color color;
        REQUIRE(SDL_ReadSurfacePixel(frame, x, y, &color.red, &color.green, &color.blue,
                                     &color.alpha));
        return color;
    };
    constexpr Color black{0, 0, 0, 255};
    REQUIRE((pixel(0, 25) == Color{255, 0, 0, 255}));
    REQUIRE((pixel(159, 25) == Color{255, 0, 0, 255}));
    REQUIRE((pixel(160, 25) == black));
    REQUIRE((pixel(169, 45) == black));
    REQUIRE((pixel(170, 45) == Color{0, 255, 0, 255}));
    REQUIRE((pixel(319, 45) == Color{0, 255, 0, 255}));
    REQUIRE((pixel(5, 105) == Color{0, 0, 255, 255}));
    REQUIRE((pixel(315, 105) == Color{0, 0, 255, 255}));
    SDL_DestroySurface(frame);
}
