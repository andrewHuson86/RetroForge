#include <retroforge/core/version.hpp>
#include <retroforge/engine/identity.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/window_system.hpp>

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
              << " - pixel-art renderer ready. Resize the window or close it to exit.\n";

    bool runtime_failed = false;
    while (window.is_open()) {
        (void)window.poll_events();
        if (!window.is_open()) {
            break;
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
            {144, 56, 64, 64},
            {255, 255, 255, 255},
            3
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

        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    renderer.shutdown();
    window.shutdown();
    return runtime_failed ? 1 : 0;
}
