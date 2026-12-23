#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>

#include <string>
#include <utility>

namespace retroforge::engine {
namespace {

core::Error make_sdl_error(std::string code, std::string operation)
{
    const char* detail = SDL_GetError();
    if (detail != nullptr && detail[0] != '\0') {
        operation += ": ";
        operation += detail;
    }

    return {
        core::ErrorCategory::internal,
        std::move(code),
        std::move(operation)
    };
}

core::Result<void> validate_config(const WindowConfig& config)
{
    if (config.title.empty()) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "window.title.empty",
            "Window title must not be empty."
        });
    }
    if (config.width <= 0 || config.height <= 0) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "window.size.invalid",
            "Window width and height must both be greater than zero."
        });
    }
    return core::Result<void>::success();
}

Key translate_scancode(SDL_Scancode scancode) noexcept
{
    switch (scancode) {
    case SDL_SCANCODE_W: return Key::w;
    case SDL_SCANCODE_A: return Key::a;
    case SDL_SCANCODE_S: return Key::s;
    case SDL_SCANCODE_D: return Key::d;
    case SDL_SCANCODE_UP: return Key::up;
    case SDL_SCANCODE_DOWN: return Key::down;
    case SDL_SCANCODE_LEFT: return Key::left;
    case SDL_SCANCODE_RIGHT: return Key::right;
    case SDL_SCANCODE_SPACE: return Key::space;
    case SDL_SCANCODE_RETURN: return Key::enter;
    case SDL_SCANCODE_ESCAPE: return Key::escape;
    case SDL_SCANCODE_F11: return Key::f11;
    default: return Key::unknown;
    }
}

} // namespace

WindowSystem::~WindowSystem()
{
    shutdown();
}

core::Result<void> WindowSystem::initialize(const WindowConfig& config)
{
    if (initialized_) {
        return core::Result<void>::failure({
            core::ErrorCategory::already_exists,
            "window.already_initialized",
            "WindowSystem is already initialized."
        });
    }

    const auto config_result = validate_config(config);
    if (!config_result) {
        return config_result;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return core::Result<void>::failure(
            make_sdl_error("window.sdl_init_failed", "SDL video initialization failed"));
    }

    SDL_WindowFlags flags = 0;
    if (config.resizable) {
        flags |= SDL_WINDOW_RESIZABLE;
    }
    if (config.high_dpi) {
        flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    }

    window_ = SDL_CreateWindow(config.title.c_str(), config.width, config.height, flags);
    if (window_ == nullptr) {
        const auto error = make_sdl_error("window.create_failed", "Window creation failed");
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return core::Result<void>::failure(error);
    }

    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (renderer_ == nullptr) {
        const auto error = make_sdl_error("window.renderer_create_failed", "Renderer creation failed");
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return core::Result<void>::failure(error);
    }

    window_id_ = SDL_GetWindowID(window_);
    width_ = config.width;
    height_ = config.height;
    initialized_ = true;
    open_ = true;
    return core::Result<void>::success();
}

void WindowSystem::shutdown() noexcept
{
    // The renderer's textures must go while the SDL renderer is still alive.
    if (pixel_renderer_ != nullptr) {
        pixel_renderer_->shutdown();
    }
    if (renderer_ != nullptr) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    window_id_ = 0;
    width_ = 0;
    height_ = 0;
    initialized_ = false;
    open_ = false;
    fullscreen_ = false;
}

bool WindowSystem::is_initialized() const noexcept
{
    return initialized_;
}

bool WindowSystem::is_open() const noexcept
{
    return initialized_ && open_;
}

std::vector<WindowEvent> WindowSystem::poll_events()
{
    std::vector<WindowEvent> events;
    if (!initialized_) {
        return events;
    }

    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            open_ = false;
            events.push_back({WindowEventType::quit_requested, width_, height_, Key::unknown});
        } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                   event.window.windowID == window_id_) {
            open_ = false;
            events.push_back({WindowEventType::quit_requested, width_, height_, Key::unknown});
        } else if ((event.type == SDL_EVENT_WINDOW_RESIZED) &&
                   event.window.windowID == window_id_) {
            width_ = event.window.data1;
            height_ = event.window.data2;
            events.push_back({WindowEventType::resized, width_, height_, Key::unknown});
        } else if ((event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
                   event.key.windowID == window_id_ && !event.key.repeat) {
            const Key key = translate_scancode(event.key.scancode);
            if (key != Key::unknown) {
                const auto type = event.type == SDL_EVENT_KEY_DOWN
                    ? WindowEventType::key_pressed
                    : WindowEventType::key_released;
                events.push_back({type, width_, height_, key});
            }
        } else if ((event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN ||
                    event.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) &&
                   event.window.windowID == window_id_) {
            fullscreen_ = event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
        } else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST &&
                   event.window.windowID == window_id_) {
            events.push_back({WindowEventType::focus_lost, width_, height_, Key::unknown});
        }
    }

    return events;
}

core::Result<void> WindowSystem::render_frame(core::Color clear_color)
{
    if (!initialized_ || renderer_ == nullptr) {
        return core::Result<void>::failure({
            core::ErrorCategory::internal,
            "window.not_initialized",
            "Cannot render because WindowSystem is not initialized."
        });
    }

    if (!SDL_SetRenderDrawColor(renderer_, clear_color.red, clear_color.green,
                                clear_color.blue, clear_color.alpha) ||
        !SDL_RenderClear(renderer_)) {
        return core::Result<void>::failure(
            make_sdl_error("window.render_failed", "Renderer clear failed"));
    }

    if (!SDL_RenderPresent(renderer_)) {
        return core::Result<void>::failure(
            make_sdl_error("window.present_failed", "Renderer presentation failed"));
    }

    return core::Result<void>::success();
}

void WindowSystem::request_close() noexcept
{
    open_ = false;
}

core::Result<void> WindowSystem::set_fullscreen(bool fullscreen)
{
    if (!initialized_) {
        return core::Result<void>::failure({
            core::ErrorCategory::internal,
            "window.not_initialized",
            "Cannot change fullscreen because WindowSystem is not initialized."
        });
    }
    if (!SDL_SetWindowFullscreen(window_, fullscreen)) {
        return core::Result<void>::failure(
            make_sdl_error("window.fullscreen_failed", "Fullscreen change failed"));
    }
    fullscreen_ = fullscreen;
    return core::Result<void>::success();
}

bool WindowSystem::is_fullscreen() const noexcept
{
    return fullscreen_;
}

int WindowSystem::width() const noexcept
{
    return width_;
}

int WindowSystem::height() const noexcept
{
    return height_;
}

} // namespace retroforge::engine
