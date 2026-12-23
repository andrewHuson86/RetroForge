#include <retroforge/core/version.hpp>
#include <retroforge/engine/identity.hpp>
#include <retroforge/engine/window_system.hpp>

#include <chrono>
#include <iostream>
#include <thread>

int main()
{
    retroforge::engine::WindowSystem window;
    const auto initialized = window.initialize();
    if (!initialized) {
        std::cerr << "Failed to initialize RetroForge window: "
                  << initialized.error().message << '\n';
        return 1;
    }

    std::cout << retroforge::engine::identity() << " v"
              << retroforge::core::version()
              << " - window system ready. Close the window to exit.\n";

    while (window.is_open()) {
        const auto events = window.poll_events();
        for (const auto& event : events) {
            if (event.type == retroforge::engine::WindowEventType::quit_requested) {
                window.request_close();
            }
        }

        const auto rendered = window.render_frame({24, 28, 40, 255});
        if (!rendered) {
            std::cerr << "Rendering failed: " << rendered.error().message << '\n';
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    window.shutdown();
    return 0;
}
