#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/window_system.hpp>

#include <catch2/catch_test_macros.hpp>

using retroforge::engine::PixelArtRenderer;
using retroforge::engine::PixelArtRendererConfig;
using retroforge::engine::PresentationRect;
using retroforge::engine::WindowSystem;
using retroforge::engine::calculate_presentation_rect;

TEST_CASE("Pixel-art presentation uses the full output at an exact integer scale")
{
    const auto rect = calculate_presentation_rect(960, 540, 320, 180);

    REQUIRE((rect == PresentationRect{0, 0, 960, 540}));
}

TEST_CASE("Pixel-art presentation letterboxes while preserving integer pixel scale")
{
    const auto rect = calculate_presentation_rect(800, 600, 320, 180, true);

    REQUIRE((rect == PresentationRect{80, 120, 640, 360}));
}

TEST_CASE("Pixel-art presentation uses fractional scaling when integer scaling is disabled")
{
    const auto rect = calculate_presentation_rect(800, 600, 320, 180, false);

    REQUIRE((rect == PresentationRect{0, 75, 800, 450}));
}

TEST_CASE("Pixel-art presentation falls back to fractional scale when output is smaller")
{
    const auto rect = calculate_presentation_rect(160, 90, 320, 180, true);

    REQUIRE((rect == PresentationRect{0, 0, 160, 90}));
}

TEST_CASE("Pixel-art presentation centers the largest integer-scaled image")
{
    const auto rect = calculate_presentation_rect(1000, 700, 320, 180, true);

    REQUIRE((rect == PresentationRect{20, 80, 960, 540}));
}

TEST_CASE("Pixel-art presentation returns an empty rectangle for invalid dimensions")
{
    REQUIRE(calculate_presentation_rect(0, 600, 320, 180) == PresentationRect{});
    REQUIRE(calculate_presentation_rect(800, 600, 0, 180) == PresentationRect{});
}

TEST_CASE("PixelArtRenderer rejects operations before initialization")
{
    PixelArtRenderer renderer;

    REQUIRE_FALSE(renderer.is_initialized());
    REQUIRE(renderer.logical_width() == 0);
    REQUIRE(renderer.logical_height() == 0);
    REQUIRE_FALSE(renderer.begin_frame());
    REQUIRE_FALSE(renderer.create_texture(1, 1, {}));
}

TEST_CASE("PixelArtRenderer requires an initialized window")
{
    WindowSystem window;
    PixelArtRenderer renderer;
    PixelArtRendererConfig config;

    const auto result = renderer.initialize(window, config);

    REQUIRE_FALSE(result);
    REQUIRE(result.error().code == "renderer.window_not_initialized");
    REQUIRE_FALSE(renderer.is_initialized());
}
