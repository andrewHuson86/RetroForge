#pragma once

#include <retroforge/core/math.hpp>
#include <retroforge/engine/input.hpp>
#include <retroforge/core/result.hpp>

#include <string>
#include <vector>

struct SDL_Renderer;
struct SDL_Window;

namespace retroforge::engine {

class PixelArtRenderer;

struct WindowConfig {
    std::string title{"RetroForge"};
    int width{960};
    int height{540};
    bool resizable{true};
    bool high_dpi{true};
};

enum class WindowEventType {
    quit_requested,
    resized,
    key_pressed,
    key_released,
    focus_lost,
    gamepad_connected,
    gamepad_disconnected,
    gamepad_button_pressed,
    gamepad_button_released,
    gamepad_axis_moved
};

struct WindowEvent {
    WindowEventType type{WindowEventType::quit_requested};
    int width{};
    int height{};
    Key key{Key::unknown};
    // Set for gamepad events. axis_value is in [-1, 1].
    DeviceId device{};
    GamepadButton button{GamepadButton::count};
    GamepadAxis axis{GamepadAxis::count};
    float axis_value{};
};

class WindowSystem {
public:
    WindowSystem() = default;
    ~WindowSystem();

    WindowSystem(const WindowSystem&) = delete;
    WindowSystem& operator=(const WindowSystem&) = delete;
    WindowSystem(WindowSystem&&) = delete;
    WindowSystem& operator=(WindowSystem&&) = delete;

    [[nodiscard]] core::Result<void> initialize(const WindowConfig& config = {});
    void shutdown() noexcept;

    [[nodiscard]] bool is_initialized() const noexcept;
    [[nodiscard]] bool is_open() const noexcept;
    [[nodiscard]] std::vector<WindowEvent> poll_events();

    [[nodiscard]] core::Result<void> render_frame(core::Color clear_color = {});
    void request_close() noexcept;

    // Borderless desktop fullscreen. The window system applies it asynchronously.
    [[nodiscard]] core::Result<void> set_fullscreen(bool fullscreen);
    [[nodiscard]] bool is_fullscreen() const noexcept;

    [[nodiscard]] int width() const noexcept;
    [[nodiscard]] int height() const noexcept;

private:
    friend class PixelArtRenderer;

    SDL_Window* window_{};
    SDL_Renderer* renderer_{};
    PixelArtRenderer* pixel_renderer_{}; // Shut down before renderer_ is destroyed.
    unsigned int window_id_{};
    int width_{};
    int height_{};
    bool initialized_{};
    bool gamepads_initialized_{};
    bool open_{};
    bool fullscreen_{};
};

} // namespace retroforge::engine
