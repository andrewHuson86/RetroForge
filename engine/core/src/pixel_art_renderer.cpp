#include <retroforge/engine/pixel_art_renderer.hpp>
#include <retroforge/engine/resource_manager.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <limits>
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

core::Error make_invalid_argument(std::string code, std::string message)
{
    return {
        core::ErrorCategory::invalid_argument,
        std::move(code),
        std::move(message)
    };
}

bool valid_rect(const core::RectI& rect) noexcept
{
    return rect.width > 0 && rect.height > 0;
}

} // namespace


PresentationRect calculate_presentation_rect(
    int output_width,
    int output_height,
    int logical_width,
    int logical_height,
    bool integer_scaling) noexcept
{
    if (output_width <= 0 || output_height <= 0 ||
        logical_width <= 0 || logical_height <= 0) {
        return {};
    }

    const double scale_x = static_cast<double>(output_width) / logical_width;
    const double scale_y = static_cast<double>(output_height) / logical_height;
    const double fit_scale = std::min(scale_x, scale_y);

    double scale = fit_scale;
    if (integer_scaling && fit_scale >= 1.0) {
        scale = std::floor(fit_scale);
    }

    const int width = std::clamp(
        static_cast<int>(std::floor(logical_width * scale)), 1, output_width);
    const int height = std::clamp(
        static_cast<int>(std::floor(logical_height * scale)), 1, output_height);

    return {
        (output_width - width) / 2,
        (output_height - height) / 2,
        width,
        height
    };
}

PixelArtRenderer::~PixelArtRenderer()
{
    shutdown();
}

core::Result<void> PixelArtRenderer::initialize(
    WindowSystem& window,
    const PixelArtRendererConfig& config)
{
    if (initialized_) {
        return core::Result<void>::failure({
            core::ErrorCategory::already_exists,
            "renderer.already_initialized",
            "PixelArtRenderer is already initialized."
        });
    }
    if (!window.is_initialized() || window.renderer_ == nullptr) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "renderer.window_not_initialized",
            "PixelArtRenderer requires an initialized WindowSystem."
        });
    }
    if (window.pixel_renderer_ != nullptr) {
        return core::Result<void>::failure({
            core::ErrorCategory::already_exists,
            "renderer.window_in_use",
            "The WindowSystem already has a PixelArtRenderer."
        });
    }
    if (config.logical_width <= 0 || config.logical_height <= 0) {
        return core::Result<void>::failure(make_invalid_argument(
            "renderer.logical_size_invalid",
            "Logical rendering width and height must both be greater than zero."));
    }

    renderer_ = window.renderer_;
    logical_target_ = SDL_CreateTexture(
        renderer_,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_TARGET,
        config.logical_width,
        config.logical_height);
    if (logical_target_ == nullptr) {
        renderer_ = nullptr;
        return core::Result<void>::failure(
            make_sdl_error("renderer.target_create_failed",
                           "Logical render-target creation failed"));
    }

    if (!SDL_SetTextureScaleMode(logical_target_, SDL_SCALEMODE_NEAREST)) {
        const auto error = make_sdl_error(
            "renderer.target_scale_mode_failed",
            "Could not set nearest-neighbor scaling on the logical render target");
        SDL_DestroyTexture(logical_target_);
        logical_target_ = nullptr;
        renderer_ = nullptr;
        return core::Result<void>::failure(error);
    }

    window_ = &window;
    window.pixel_renderer_ = this;
    config_ = config;
    initialized_ = true;
    frame_open_ = false;
    commands_.clear();
    textures_.clear();
    next_sequence_ = 0;
    return core::Result<void>::success();
}

void PixelArtRenderer::shutdown() noexcept
{
    frame_open_ = false;
    commands_.clear();
    if (resources_ != nullptr) {
        resources_->detach_renderer();
        resources_ = nullptr;
    }

    if (renderer_ != nullptr && logical_target_ != nullptr) {
        SDL_SetRenderTarget(renderer_, nullptr);
    }
    for (auto& [handle, texture] : textures_) {
        (void)handle;
        if (texture != nullptr) {
            SDL_DestroyTexture(texture);
        }
    }
    textures_.clear();

    if (logical_target_ != nullptr) {
        SDL_DestroyTexture(logical_target_);
        logical_target_ = nullptr;
    }

    if (window_ != nullptr) {
        window_->pixel_renderer_ = nullptr;
    }
    renderer_ = nullptr;
    window_ = nullptr;
    config_ = {};
    next_sequence_ = 0;
    initialized_ = false;
}

bool PixelArtRenderer::is_initialized() const noexcept
{
    return initialized_;
}

int PixelArtRenderer::logical_width() const noexcept
{
    return initialized_ ? config_.logical_width : 0;
}

int PixelArtRenderer::logical_height() const noexcept
{
    return initialized_ ? config_.logical_height : 0;
}

core::Result<TextureHandle> PixelArtRenderer::create_texture(
    int width,
    int height,
    std::span<const std::uint8_t> rgba_pixels)
{
    if (!initialized_ || renderer_ == nullptr) {
        return core::Result<TextureHandle>::failure({
            core::ErrorCategory::internal,
            "renderer.not_initialized",
            "Cannot create a texture before PixelArtRenderer initialization."
        });
    }
    if (width <= 0 || height <= 0 ||
        width > std::numeric_limits<int>::max() / 4) {
        return core::Result<TextureHandle>::failure(make_invalid_argument(
            "renderer.texture_size_invalid",
            "Texture dimensions must be positive and the RGBA row pitch must fit in an int."));
    }

    const auto pixel_count = static_cast<std::uint64_t>(width) *
                             static_cast<std::uint64_t>(height);
    if (pixel_count > std::numeric_limits<std::size_t>::max() / 4U ||
        rgba_pixels.size() != static_cast<std::size_t>(pixel_count * 4U)) {
        return core::Result<TextureHandle>::failure(make_invalid_argument(
            "renderer.texture_data_size_invalid",
            "RGBA texture data must contain exactly width * height * 4 bytes."));
    }
    if (next_texture_id_ == 0) {
        return core::Result<TextureHandle>::failure({
            core::ErrorCategory::already_exists,
            "renderer.texture_id_exhausted",
            "No additional texture handles are available."
        });
    }

    SDL_Texture* texture = SDL_CreateTexture(
        renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, width, height);
    if (texture == nullptr) {
        return core::Result<TextureHandle>::failure(
            make_sdl_error("renderer.texture_create_failed", "Texture creation failed"));
    }

    if (!SDL_UpdateTexture(texture, nullptr, rgba_pixels.data(), width * 4) ||
        !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST) ||
        !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND)) {
        const auto error = make_sdl_error(
            "renderer.texture_setup_failed", "Texture pixel upload or setup failed");
        SDL_DestroyTexture(texture);
        return core::Result<TextureHandle>::failure(error);
    }

    const TextureHandle handle{next_texture_id_++};
    textures_.emplace_back(handle, texture);
    return core::Result<TextureHandle>::success(handle);
}

core::Result<void> PixelArtRenderer::destroy_texture(TextureHandle texture)
{
    if (!initialized_) {
        return core::Result<void>::failure({
            core::ErrorCategory::internal,
            "renderer.not_initialized",
            "Cannot destroy a texture before PixelArtRenderer initialization."
        });
    }
    const bool queued_for_frame = std::any_of(
        commands_.begin(), commands_.end(),
        [texture](const DrawCommand& command) {
            return command.type == DrawCommand::Type::sprite &&
                   command.sprite.texture == texture;
        });
    if (queued_for_frame) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "renderer.texture_in_use",
            "A texture cannot be destroyed while a queued sprite command references it."
        });
    }

    const auto found = std::find_if(
        textures_.begin(), textures_.end(),
        [texture](const auto& entry) { return entry.first == texture; });
    if (found == textures_.end()) {
        return core::Result<void>::failure({
            core::ErrorCategory::not_found,
            "renderer.texture_not_found",
            "The requested texture handle is not owned by this renderer."
        });
    }

    SDL_DestroyTexture(found->second);
    textures_.erase(found);
    return core::Result<void>::success();
}

void PixelArtRenderer::discard_texture(TextureHandle texture) noexcept
{
    std::erase_if(commands_, [texture](const DrawCommand& command) {
        return command.type == DrawCommand::Type::sprite &&
               command.sprite.texture == texture;
    });
    std::erase_if(textures_, [texture](const auto& entry) {
        if (entry.first != texture) {
            return false;
        }
        SDL_DestroyTexture(entry.second);
        return true;
    });
}

core::Result<void> PixelArtRenderer::begin_frame(core::Color clear_color)
{
    if (!initialized_ || renderer_ == nullptr || logical_target_ == nullptr) {
        return core::Result<void>::failure({
            core::ErrorCategory::internal,
            "renderer.not_initialized",
            "Cannot begin a frame before PixelArtRenderer initialization."
        });
    }
    if (!SDL_SetRenderTarget(renderer_, logical_target_) ||
        !SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE) ||
        !SDL_SetRenderDrawColor(renderer_, clear_color.red, clear_color.green,
                                clear_color.blue, clear_color.alpha) ||
        !SDL_RenderClear(renderer_)) {
        frame_open_ = false;
        return core::Result<void>::failure(
            make_sdl_error("renderer.begin_frame_failed",
                           "Could not select or clear the logical render target"));
    }

    commands_.clear();
    next_sequence_ = 0;
    view_ = {};
    frame_open_ = true;
    return core::Result<void>::success();
}

core::Result<void> PixelArtRenderer::set_view(core::RectI area)
{
    if (!frame_open_) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "renderer.frame_not_open",
            "Begin a frame before setting a view."
        });
    }
    if (!valid_rect(area)) {
        return core::Result<void>::failure(make_invalid_argument(
            "renderer.view_invalid",
            "View width and height must both be greater than zero."));
    }
    view_ = area;
    return core::Result<void>::success();
}

void PixelArtRenderer::reset_view() noexcept
{
    view_ = {};
}

core::Result<void> PixelArtRenderer::draw_rectangle(
    core::RectI destination,
    core::Color color,
    int layer)
{
    if (!frame_open_) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "renderer.frame_not_open",
            "Begin a frame before queuing draw commands."
        });
    }
    if (!valid_rect(destination)) {
        return core::Result<void>::failure(make_invalid_argument(
            "renderer.rectangle_invalid",
            "Rectangle width and height must both be greater than zero."));
    }

    DrawCommand command;
    command.type = DrawCommand::Type::rectangle;
    command.destination = destination;
    command.color = color;
    command.layer = layer;
    command.sequence = next_sequence_++;
    command.view = view_;
    commands_.push_back(command);
    return core::Result<void>::success();
}

core::Result<void> PixelArtRenderer::draw_sprite(const SpriteDrawCommand& command)
{
    if (!frame_open_) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "renderer.frame_not_open",
            "Begin a frame before queuing draw commands."
        });
    }
    if (!command.texture.is_valid() || !valid_rect(command.destination)) {
        return core::Result<void>::failure(make_invalid_argument(
            "renderer.sprite_command_invalid",
            "Sprite commands require a valid texture and positive destination size."));
    }

    const auto found = std::find_if(
        textures_.begin(), textures_.end(),
        [&command](const auto& entry) { return entry.first == command.texture; });
    if (found == textures_.end()) {
        return core::Result<void>::failure({
            core::ErrorCategory::not_found,
            "renderer.texture_not_found",
            "The sprite texture handle is not owned by this renderer."
        });
    }

    if ((command.source.width == 0) != (command.source.height == 0) ||
        command.source.width < 0 || command.source.height < 0 ||
        (command.source.width == 0 &&
         (command.source.x != 0 || command.source.y != 0)) ||
        (command.source.width > 0 &&
         (command.source.x < 0 || command.source.y < 0))) {
        return core::Result<void>::failure(make_invalid_argument(
            "renderer.sprite_source_invalid",
            "Sprite source must be the full texture or a positive, non-negative sub-rectangle."));
    }

    if (command.source.width > 0) {
        float texture_width = 0.0F;
        float texture_height = 0.0F;
        if (!SDL_GetTextureSize(found->second, &texture_width, &texture_height)) {
            return core::Result<void>::failure(
                make_sdl_error("renderer.texture_query_failed",
                               "Could not query sprite texture dimensions"));
        }
        if (static_cast<float>(command.source.x) + static_cast<float>(command.source.width) > texture_width ||
            static_cast<float>(command.source.y) + static_cast<float>(command.source.height) > texture_height) {
            return core::Result<void>::failure(make_invalid_argument(
                "renderer.sprite_source_out_of_bounds",
                "Sprite source rectangle extends beyond the texture dimensions."));
        }
    }

    DrawCommand queued;
    queued.type = DrawCommand::Type::sprite;
    queued.destination = command.destination;
    queued.sprite = command;
    queued.layer = command.layer;
    queued.sequence = next_sequence_++;
    queued.view = view_;
    commands_.push_back(queued);
    return core::Result<void>::success();
}

core::Result<void> PixelArtRenderer::present()
{
    if (!frame_open_ || !initialized_ || renderer_ == nullptr || window_ == nullptr) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument,
            "renderer.frame_not_open",
            "Begin a frame before presenting it."
        });
    }

    std::stable_sort(commands_.begin(), commands_.end(),
        [](const DrawCommand& left, const DrawCommand& right) {
            if (left.layer != right.layer) {
                return left.layer < right.layer;
            }
            return left.sequence < right.sequence;
        });

    if (!SDL_SetRenderTarget(renderer_, logical_target_)) {
        frame_open_ = false;
        return core::Result<void>::failure(
            make_sdl_error("renderer.target_select_failed",
                           "Could not select the logical render target"));
    }

    for (const auto& command : commands_) {
        const bool in_view = command.view.width > 0;
        const SDL_Rect clip{command.view.x, command.view.y,
                            command.view.width, command.view.height};
        if (!SDL_SetRenderClipRect(renderer_, in_view ? &clip : nullptr)) {
            frame_open_ = false;
            return core::Result<void>::failure(
                make_sdl_error("renderer.clip_failed", "Could not clip drawing to the view"));
        }

        const SDL_FRect destination{
            static_cast<float>(command.destination.x) + static_cast<float>(command.view.x),
            static_cast<float>(command.destination.y) + static_cast<float>(command.view.y),
            static_cast<float>(command.destination.width),
            static_cast<float>(command.destination.height)
        };

        if (command.type == DrawCommand::Type::rectangle) {
            if (!SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND) ||
                !SDL_SetRenderDrawColor(renderer_, command.color.red,
                                        command.color.green, command.color.blue,
                                        command.color.alpha) ||
                !SDL_RenderFillRect(renderer_, &destination)) {
                frame_open_ = false;
                return core::Result<void>::failure(
                    make_sdl_error("renderer.rectangle_draw_failed",
                                   "Rectangle drawing failed"));
            }
            continue;
        }

        const auto texture_entry = std::find_if(
            textures_.begin(), textures_.end(),
            [&command](const auto& entry) {
                return entry.first == command.sprite.texture;
            });
        if (texture_entry == textures_.end()) {
            frame_open_ = false;
            return core::Result<void>::failure({
                core::ErrorCategory::not_found,
                "renderer.texture_not_found",
                "A queued sprite texture was destroyed before presentation."
            });
        }

        SDL_Texture* texture = texture_entry->second;
        const auto& tint = command.sprite.tint;
        if (!SDL_SetTextureColorMod(texture, tint.red, tint.green, tint.blue) ||
            !SDL_SetTextureAlphaMod(texture, tint.alpha)) {
            frame_open_ = false;
            return core::Result<void>::failure(
                make_sdl_error("renderer.sprite_tint_failed",
                               "Could not apply sprite tint or transparency"));
        }

        SDL_FRect source{};
        const SDL_FRect* source_pointer = nullptr;
        if (command.sprite.source.width > 0) {
            source = {
                static_cast<float>(command.sprite.source.x),
                static_cast<float>(command.sprite.source.y),
                static_cast<float>(command.sprite.source.width),
                static_cast<float>(command.sprite.source.height)
            };
            source_pointer = &source;
        }

        int flip = SDL_FLIP_NONE;
        if (command.sprite.flip_horizontal) {
            flip |= SDL_FLIP_HORIZONTAL;
        }
        if (command.sprite.flip_vertical) {
            flip |= SDL_FLIP_VERTICAL;
        }
        if (!SDL_RenderTextureRotated(renderer_, texture, source_pointer, &destination,
                                      0.0, nullptr, static_cast<SDL_FlipMode>(flip))) {
            frame_open_ = false;
            return core::Result<void>::failure(
                make_sdl_error("renderer.sprite_draw_failed", "Sprite drawing failed"));
        }
    }

    int output_width = 0;
    int output_height = 0;
    // The clip rectangle belongs to the logical target, so clear it there.
    if (!SDL_SetRenderClipRect(renderer_, nullptr) ||
        !SDL_SetRenderTarget(renderer_, nullptr) ||
        !SDL_GetRenderOutputSize(renderer_, &output_width, &output_height)) {
        frame_open_ = false;
        return core::Result<void>::failure(
            make_sdl_error("renderer.output_size_failed",
                           "Could not restore the window target or query output size"));
    }

    // A minimized window can temporarily report an empty render output.
    // Skip presentation for that frame rather than treating minimization as fatal.
    if (output_width <= 0 || output_height <= 0) {
        frame_open_ = false;
        commands_.clear();
        return core::Result<void>::success();
    }

    if (!SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE) ||
        !SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255) ||
        !SDL_RenderClear(renderer_)) {
        frame_open_ = false;
        return core::Result<void>::failure(
            make_sdl_error("renderer.letterbox_clear_failed",
                           "Could not clear the output for letterboxing"));
    }

    const auto viewport = calculate_presentation_rect(
        output_width, output_height,
        config_.logical_width, config_.logical_height,
        config_.integer_scaling);
    const SDL_FRect destination{
        static_cast<float>(viewport.x),
        static_cast<float>(viewport.y),
        static_cast<float>(viewport.width),
        static_cast<float>(viewport.height)
    };

    if (viewport.width <= 0 || viewport.height <= 0 ||
        !SDL_RenderTexture(renderer_, logical_target_, nullptr, &destination) ||
        !SDL_RenderPresent(renderer_)) {
        frame_open_ = false;
        return core::Result<void>::failure(
            make_sdl_error("renderer.present_failed",
                           "Could not scale and present the logical render target"));
    }

    frame_open_ = false;
    commands_.clear();
    return core::Result<void>::success();
}

} // namespace retroforge::engine
