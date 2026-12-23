#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>

using retroforge::engine::PixelArtRenderer;
using retroforge::engine::WindowSystem;

namespace {

// SDL's dummy video driver and software renderer need no display.
void use_headless_drivers()
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
}

constexpr std::array<std::uint8_t, 4> white_pixel{255, 255, 255, 255};

} // namespace

TEST_CASE("Window shutdown shuts down its renderer first")
{
    use_headless_drivers();
    WindowSystem window;
    PixelArtRenderer renderer;
    REQUIRE(window.initialize());
    REQUIRE(renderer.initialize(window));
    REQUIRE(renderer.create_texture(1, 1, white_pixel));

    window.shutdown();

    REQUIRE_FALSE(renderer.is_initialized());
    REQUIRE_FALSE(renderer.begin_frame());
    renderer.shutdown();
}

TEST_CASE("A window may be destroyed before a renderer declared ahead of it")
{
    use_headless_drivers();
    PixelArtRenderer renderer;
    {
        WindowSystem window;
        REQUIRE(window.initialize());
        REQUIRE(renderer.initialize(window));
    }
    REQUIRE_FALSE(renderer.is_initialized());
}

TEST_CASE("A window accepts one renderer at a time across repeated lifecycles")
{
    use_headless_drivers();
    WindowSystem window;
    PixelArtRenderer first;
    PixelArtRenderer second;

    for (int cycle = 0; cycle < 3; ++cycle) {
        REQUIRE(window.initialize());
        REQUIRE(first.initialize(window));
        const auto rejected = second.initialize(window);
        REQUIRE_FALSE(rejected);
        REQUIRE(rejected.error().code == "renderer.window_in_use");
        REQUIRE(first.begin_frame());
        REQUIRE(first.present());
        first.shutdown();
        REQUIRE(second.initialize(window));
        window.shutdown();
        REQUIRE_FALSE(second.is_initialized());
    }
}

TEST_CASE("Texture handles are not reused after renderer reinitialization")
{
    use_headless_drivers();
    WindowSystem window;
    PixelArtRenderer renderer;
    REQUIRE(window.initialize());
    REQUIRE(renderer.initialize(window));
    const auto old_texture = renderer.create_texture(1, 1, white_pixel);
    REQUIRE(old_texture);
    renderer.shutdown();

    REQUIRE(renderer.initialize(window));
    const auto new_texture = renderer.create_texture(1, 1, white_pixel);
    REQUIRE(new_texture);

    REQUIRE_FALSE(old_texture.value() == new_texture.value());
    REQUIRE_FALSE(renderer.destroy_texture(old_texture.value()));
}

TEST_CASE("WindowSystem toggles fullscreen only while initialized")
{
    use_headless_drivers();
    WindowSystem window;
    REQUIRE_FALSE(window.set_fullscreen(true));
    REQUIRE(window.initialize());

    REQUIRE(window.set_fullscreen(true));
    REQUIRE(window.is_fullscreen());
    REQUIRE(window.set_fullscreen(false));
    REQUIRE_FALSE(window.is_fullscreen());

    REQUIRE(window.set_fullscreen(true));
    window.shutdown();
    REQUIRE_FALSE(window.is_fullscreen());
}
