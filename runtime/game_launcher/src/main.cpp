#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/core/version.hpp>
#include <retroforge/engine/animation.hpp>
#include <retroforge/engine/frame_clock.hpp>
#include <retroforge/engine/identity.hpp>
#include <retroforge/engine/input.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/resource_manager.hpp>
#include <retroforge/engine/sprite.hpp>
#include <retroforge/engine/window_system.hpp>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

namespace {

namespace core = retroforge::core;

// Stand-ins for project data until assets are loaded from a project.
core::SpriteDefinition demo_definition(
    const char* name, core::AssetId texture, const core::SpriteData& data)
{
    core::AssetMetadata metadata;
    metadata.id = core::AssetId::generate().value();
    metadata.kind = core::AssetKind::sprite;
    metadata.display_name = name;
    metadata.dependencies = {{texture, std::string{core::sprite_texture_role}}};
    return {std::move(metadata), data};
}

core::AnimationDefinition demo_animation(core::AssetId first, core::AssetId second)
{
    core::AssetMetadata metadata;
    metadata.id = core::AssetId::generate().value();
    metadata.kind = core::AssetKind::animation;
    metadata.display_name = "Blink";
    const std::string role{core::animation_sprite_role};
    metadata.dependencies = {{first, role}, {second, role}};
    return {std::move(metadata), {{{first, 400, {}}, {second, 400, {}}}}};
}

} // namespace

int main()
{
    retroforge::engine::WindowSystem window;
    const auto window_result = window.initialize();
    if (!window_result) {
        std::cerr << "Failed to initialize RetroForge window: "
                  << window_result.error().message << '\n';
        return 1;
    }

    retroforge::engine::PixelArtRenderer renderer;
    retroforge::engine::PixelArtRendererConfig renderer_config;
    renderer_config.logical_width = 320;
    renderer_config.logical_height = 180;
    renderer_config.integer_scaling = true;

    const auto renderer_result = renderer.initialize(window, renderer_config);
    if (!renderer_result) {
        std::cerr << "Failed to initialize pixel-art renderer: "
                  << renderer_result.error().message << '\n';
        window.shutdown();
        return 1;
    }

    retroforge::engine::ResourceManager resources;
    const auto resources_ready = resources.initialize(renderer);
    const auto base = retroforge::engine::executable_directory();
    if (!resources_ready || !base) {
        std::cerr << (!resources_ready ? resources_ready.error() : base.error()).message << '\n';
        return 1;
    }
    const auto image_id = core::AssetId::generate().value();
    const auto sheet_id = core::AssetId::generate().value();
    const auto load = [&](const char* name, const char* file) {
        const auto loaded = resources.load_texture(name, base.value() / "assets" / file);
        return loaded
            ? resources.texture(loaded.value())
            : core::Result<retroforge::engine::TextureResource>::failure(loaded.error());
    };
    const auto image = load("demo_sprite", "demo_sprite.png");
    const auto sheet = load("demo_sheet", "demo_sheet.png");
    if (!image || !sheet) {
        std::cerr << (!image ? image.error() : sheet.error()).message << '\n';
        return 1;
    }

    // The sheet holds two 16x16 frames side by side.
    constexpr core::RectI arrow{0, 0, 16, 16};
    constexpr core::RectI flag{16, 0, 16, 16};
    const auto player = demo_definition("Player", image_id, {{}, {64, 64}, {32, 32}});
    struct Placed {
        core::SpriteDefinition definition;
        core::Vec2i position;
    };
    const std::vector<Placed> scenery{
        {demo_definition("Arrow", sheet_id, {arrow, {32, 32}, {16, 32}}), {48, 132}},
        {demo_definition("Arrow mirrored", sheet_id, {arrow, {32, 32}, {16, 32}, {}, true}), {88, 132}},
        {demo_definition("Flag", sheet_id, {flag, {}, {8, 16}}), {232, 132}},
        {demo_definition("Flag upside down", sheet_id, {flag, {}, {8, 16}, {}, false, true}), {256, 132}},
        {demo_definition("Flag large", sheet_id, {flag, {48, 48}, {24, 48}}), {284, 132}},
    };

    // One animated sprite, alternating between the two sheet images.
    const auto blink_arrow = demo_definition("Blink arrow", sheet_id, {arrow, {32, 32}, {16, 32}});
    const auto blink_flag = demo_definition("Blink flag", sheet_id, {flag, {32, 32}, {16, 32}});
    retroforge::engine::AnimationController blink;
    const auto blinking = blink.start(std::make_shared<core::AnimationDefinition>(
        demo_animation(blink_arrow.id(), blink_flag.id())));
    if (!blinking) {
        std::cerr << blinking.error().message << '\n';
        return 1;
    }

    std::cout << retroforge::engine::identity() << " v"
              << retroforge::core::version()
              << " - pixel-art renderer ready. Move with WASD or arrows; F11 toggles fullscreen; Escape or close to exit.\n";

    bool runtime_failed = false;
    using retroforge::engine::Action;
    using retroforge::engine::WindowEventType;

    retroforge::engine::InputState input;
    retroforge::engine::FixedStepClock clock;
    auto previous = std::chrono::steady_clock::now();
    int sprite_x = 176; // The player sprite's origin, at its center.
    int sprite_y = 88;
    constexpr int sprite_half = 32;
    constexpr int pixels_per_step = 2; // 120 logical pixels per second at 60 Hz.

    while (window.is_open()) {
        for (const auto& event : window.poll_events()) {
            if (event.type == WindowEventType::key_pressed &&
                event.key == retroforge::engine::Key::f11) {
                const auto toggled = window.set_fullscreen(!window.is_fullscreen());
                if (!toggled) {
                    std::cerr << toggled.error().message << '\n';
                }
            } else if (event.type == WindowEventType::key_pressed) {
                input.key_down(event.key);
            } else if (event.type == WindowEventType::key_released) {
                input.key_up(event.key);
            } else if (event.type == WindowEventType::focus_lost) {
                input.release_all();
            }
        }
        if (!window.is_open()) {
            break;
        }

        const auto now = std::chrono::steady_clock::now();
        const int steps = clock.advance(now - previous);
        previous = now;
        for (int step = 0; step < steps; ++step) {
            if (input.pressed(Action::cancel)) {
                window.request_close();
            }
            const int dx = static_cast<int>(input.held(Action::move_right)) -
                           static_cast<int>(input.held(Action::move_left));
            const int dy = static_cast<int>(input.held(Action::move_down)) -
                           static_cast<int>(input.held(Action::move_up));
            sprite_x = std::clamp(sprite_x + dx * pixels_per_step,
                                  sprite_half, renderer_config.logical_width - sprite_half);
            sprite_y = std::clamp(sprite_y + dy * pixels_per_step,
                                  sprite_half, renderer_config.logical_height - sprite_half);
            // The demo frames raise no events.
            static_cast<void>(blink.update(clock.step()));
            input.end_step();
        }

        const auto begin = renderer.begin_frame({18, 24, 38, 255});
        if (!begin) {
            std::cerr << "Could not begin frame: " << begin.error().message << '\n';
            runtime_failed = true;
            break;
        }

        const auto background = renderer.draw_rectangle(
            {12, 12, 296, 156}, {32, 46, 68, 255}, 0);
        const auto ground = renderer.draw_rectangle(
            {12, 132, 296, 36}, {42, 92, 74, 255}, 1);
        const auto panel = renderer.draw_rectangle(
            {24, 24, 92, 48}, {80, 54, 112, 220}, 2);
        const auto foreground = renderer.draw_rectangle(
            {176, 92, 112, 24}, {210, 104, 64, 192}, 4);

        bool sprites_drawn = true;
        const auto draw = [&](const core::SpriteDefinition& definition,
                              core::Vec2i position, int layer) {
            // Both textures are loaded, so the asset ID only picks between them.
            const auto& texture =
                definition.texture_id().value() == image_id ? image : sheet;
            const auto command = retroforge::engine::make_sprite_command(
                definition, texture.value(), position, layer);
            sprites_drawn = command && renderer.draw_sprite(command.value()) && sprites_drawn;
        };
        for (const auto& placed : scenery) {
            draw(placed.definition, placed.position, 3);
        }
        const bool first = blink.sprite_id() == blink_arrow.id();
        draw(first ? blink_arrow : blink_flag, {144, 132}, 3);
        draw(player, {sprite_x, sprite_y}, 5);

        if (!background || !ground || !panel || !sprites_drawn || !foreground) {
            std::cerr << "Could not queue demonstration drawing commands.\n";
            runtime_failed = true;
            break;
        }

        const auto presented = renderer.present();
        if (!presented) {
            std::cerr << "Rendering failed: " << presented.error().message << '\n';
            runtime_failed = true;
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }

    resources.shutdown();
    renderer.shutdown();
    window.shutdown();
    return runtime_failed ? 1 : 0;
}
