#pragma once

#include <retroforge/core/math.hpp>
#include <retroforge/core/result.hpp>

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace retroforge::engine {

class ResourceManager;
class WindowSystem;

struct PixelArtRendererConfig {
    int logical_width{320};
    int logical_height{180};
    bool integer_scaling{true};
};

struct TextureHandle {
    std::uint32_t value{};

    [[nodiscard]] bool is_valid() const noexcept { return value != 0; }
    friend bool operator==(const TextureHandle&, const TextureHandle&) = default;
};

struct SpriteDrawCommand {
    TextureHandle texture;
    core::RectI source;
    core::RectI destination;
    core::Color tint{255, 255, 255, 255};
    int layer{};
    bool flip_horizontal{};
    bool flip_vertical{};
};

struct PresentationRect {
    int x{};
    int y{};
    int width{};
    int height{};

    friend bool operator==(const PresentationRect&, const PresentationRect&) = default;
};

// Computes an aspect-preserving destination rectangle. Integer scaling is used
// when it fits; smaller outputs fall back to fractional scaling.
[[nodiscard]] PresentationRect calculate_presentation_rect(
    int output_width,
    int output_height,
    int logical_width,
    int logical_height,
    bool integer_scaling = true) noexcept;

class PixelArtRenderer {
public:
    PixelArtRenderer() = default;
    ~PixelArtRenderer();

    PixelArtRenderer(const PixelArtRenderer&) = delete;
    PixelArtRenderer& operator=(const PixelArtRenderer&) = delete;
    PixelArtRenderer(PixelArtRenderer&&) = delete;
    PixelArtRenderer& operator=(PixelArtRenderer&&) = delete;

    [[nodiscard]] core::Result<void> initialize(
        WindowSystem& window,
        const PixelArtRendererConfig& config = {});
    void shutdown() noexcept;

    [[nodiscard]] bool is_initialized() const noexcept;
    [[nodiscard]] int logical_width() const noexcept;
    [[nodiscard]] int logical_height() const noexcept;

    // Pixel data is tightly packed RGBA8, four bytes per pixel.
    [[nodiscard]] core::Result<TextureHandle> create_texture(
        int width,
        int height,
        std::span<const std::uint8_t> rgba_pixels);
    [[nodiscard]] core::Result<void> destroy_texture(TextureHandle texture);

    [[nodiscard]] core::Result<void> begin_frame(core::Color clear_color = {0, 0, 0, 255});
    // Until reset_view or the next begin_frame, draw coordinates are relative
    // to the top left of area (logical pixels) and drawing is clipped to it.
    // Layers order the whole frame, across views.
    [[nodiscard]] core::Result<void> set_view(core::RectI area);
    void reset_view() noexcept;
    [[nodiscard]] core::Result<void> draw_rectangle(
        core::RectI destination,
        core::Color color,
        int layer = 0);
    [[nodiscard]] core::Result<void> draw_sprite(const SpriteDrawCommand& command);
    [[nodiscard]] core::Result<void> present();

private:
    friend class ResourceManager;

    // Destroys a texture along with any sprites queued for it.
    void discard_texture(TextureHandle texture) noexcept;

    struct DrawCommand {
        enum class Type { rectangle, sprite };

        Type type{Type::rectangle};
        core::RectI destination{};
        core::Color color{};
        SpriteDrawCommand sprite{};
        int layer{};
        std::uint64_t sequence{};
        core::RectI view{}; // Empty for the whole screen.
    };

    SDL_Renderer* renderer_{};
    SDL_Texture* logical_target_{};
    WindowSystem* window_{};
    ResourceManager* resources_{}; // Told when textures are destroyed.
    PixelArtRendererConfig config_{};
    core::RectI view_{};
    std::vector<DrawCommand> commands_;
    std::vector<std::pair<TextureHandle, SDL_Texture*>> textures_;
    std::uint32_t next_texture_id_{1};
    std::uint64_t next_sequence_{};
    bool initialized_{};
    bool frame_open_{};
};

} // namespace retroforge::engine
