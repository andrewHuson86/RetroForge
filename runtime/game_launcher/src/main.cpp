#include <retroforge/core/version.hpp>
#include <retroforge/engine/frame_clock.hpp>
#include <retroforge/engine/identity.hpp>
#include <retroforge/engine/input.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/window_system.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

namespace {

std::vector<std::uint8_t> make_test_sprite()
{
    constexpr int size = 16;
    std::vector<std::uint8_t> pixels(size * size * 4, 0);

    for (int y = 1; y < size - 1; ++y) {
        for (int x = 1; x < size - 1; ++x) {
            const bool border = x == 1 || y == 1 || x == size - 2 || y == size - 2;
            const bool highlight = ((x / 3) + (y / 3)) % 2 == 0;
            const std::size_t offset = static_cast<std::size_t>((y * size + x) * 4);
            pixels[offset] = border ? 24 : (highlight ? 246 : 232);
            pixels[offset + 1] = border ? 32 : (highlight ? 196 : 112);
            pixels[offset + 2] = border ? 48 : (highlight ? 72 : 48);
            pixels[offset + 3] = 255;
        }
    }

    // Transparent two-pixel notches make the test image visibly sprite-like.
    for (int y = 0; y < 3; ++y) {
        for (const int x : std::array{4, 11}) {
            const std::size_t offset = static_cast<std::size_t>((y * size + x) * 4);
            pixels[offset + 3] = 0;
        }
    }
    return pixels;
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

    const auto sprite_pixels = make_test_sprite();
    const auto sprite_result = renderer.create_texture(16, 16, sprite_pixels);
    if (!sprite_result) {
        std::cerr << "Failed to create demonstration sprite: "
                  << sprite_result.error().message << '\n';
        renderer.shutdown();
        window.shutdown();
        return 1;
    }
    const auto sprite = sprite_result.value();

    std::cout << retroforge::engine::identity() << " v"
              << retroforge::core::version()
              << " - pixel-art renderer ready. Move with WASD or arrows; F11 toggles fullscreen; Escape or close to exit.\n";

    bool runtime_failed = false;
    using retroforge::engine::Action;
    using retroforge::engine::WindowEventType;

    retroforge::engine::InputState input;
    retroforge::engine::FixedStepClock clock;
    auto previous = std::chrono::steady_clock::now();
    int sprite_x = 144;
    int sprite_y = 56;
    constexpr int sprite_size = 64;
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
                                  0, renderer_config.logical_width - sprite_size);
            sprite_y = std::clamp(sprite_y + dy * pixels_per_step,
                                  0, renderer_config.logical_height - sprite_size);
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
        const auto sprite_draw = renderer.draw_sprite({
            sprite,
            {0, 0, 16, 16},
            {sprite_x, sprite_y, sprite_size, sprite_size},
            {255, 255, 255, 255},
            5
        });
        const auto foreground = renderer.draw_rectangle(
            {176, 92, 112, 24}, {210, 104, 64, 192}, 4);

        if (!background || !ground || !panel || !sprite_draw || !foreground) {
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

    renderer.shutdown();
    window.shutdown();
    return runtime_failed ? 1 : 0;
}
