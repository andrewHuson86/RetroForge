#include <retroforge/engine/window_system.hpp>

#include <catch2/catch_test_macros.hpp>

using retroforge::engine::WindowConfig;
using retroforge::engine::WindowEventType;
using retroforge::engine::WindowSystem;

TEST_CASE("WindowSystem starts uninitialized and can be shut down repeatedly")
{
    WindowSystem window;

    REQUIRE_FALSE(window.is_initialized());
    REQUIRE_FALSE(window.is_open());
    REQUIRE(window.width() == 0);
    REQUIRE(window.height() == 0);
    REQUIRE(window.poll_events().empty());

    window.shutdown();
    window.shutdown();

    REQUIRE_FALSE(window.is_initialized());
}

TEST_CASE("WindowSystem rejects invalid window configuration before SDL initialization")
{
    WindowSystem window;

    SECTION("empty title")
    {
        WindowConfig config;
        config.title.clear();

        const auto result = window.initialize(config);

        REQUIRE_FALSE(result);
        REQUIRE(result.error().category == retroforge::core::ErrorCategory::invalid_argument);
        REQUIRE(result.error().code == "window.title.empty");
        REQUIRE_FALSE(window.is_initialized());
    }

    SECTION("non-positive dimensions")
    {
        WindowConfig config;
        config.width = 0;

        const auto result = window.initialize(config);

        REQUIRE_FALSE(result);
        REQUIRE(result.error().category == retroforge::core::ErrorCategory::invalid_argument);
        REQUIRE(result.error().code == "window.size.invalid");
        REQUIRE_FALSE(window.is_initialized());
    }
}

TEST_CASE("WindowSystem reports rendering unavailable before initialization")
{
    WindowSystem window;

    const auto result = window.render_frame();

    REQUIRE_FALSE(result);
    REQUIRE(result.error().code == "window.not_initialized");
}

TEST_CASE("Window event types expose quit and resize notifications")
{
    const retroforge::engine::WindowEvent quit{WindowEventType::quit_requested, 800, 600};
    const retroforge::engine::WindowEvent resize{WindowEventType::resized, 1024, 768};

    REQUIRE(quit.type == WindowEventType::quit_requested);
    REQUIRE(resize.type == WindowEventType::resized);
    REQUIRE(resize.width == 1024);
    REQUIRE(resize.height == 768);
}
