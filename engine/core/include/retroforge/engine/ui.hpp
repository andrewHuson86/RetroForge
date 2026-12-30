#pragma once

#include <retroforge/core/math.hpp>
#include <retroforge/core/result.hpp>
#include <retroforge/engine/input.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>

#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Player-facing UI. It is unrelated to the editors' Dear ImGui interfaces.
namespace retroforge::engine {

enum class UiElementType { panel, text, image, button, list };
enum class UiAlign { start, center, end };

struct UiElement {
    UiElementType type{UiElementType::panel};
    std::string id; // Required for buttons and lists; unique within a screen.
    UiAlign anchor_x{UiAlign::start};
    UiAlign anchor_y{UiAlign::start};
    core::Vec2i offset; // From the anchor, in unscaled pixels.
    core::Vec2i size;   // Zero is allowed for text only: it takes the text's size.
    std::string text;
    std::string image;  // Name given to the image lookup.
    std::vector<std::string> items;
    core::Color color{255, 255, 255, 255};
    std::string target; // Button: screen to open.
    bool back{};        // Button: returns to the previous screen.
    bool enabled{true}; // A disabled button or list cannot take focus.
};

// Names for the game to play; there is no audio yet. Empty means silent.
struct UiSounds {
    std::string move;
    std::string select;
    std::string back;
};

struct UiScreen {
    std::string name;
    std::vector<UiElement> elements; // Drawn, and focused, in this order.
    int transition_ms{};             // Fade-in; input is ignored meanwhile.
    bool wrap{true};     // Focus wraps from the last element to the first.
    bool cancel{true};   // The cancel action leaves the screen.
    UiSounds sounds;
};

// Reads {"screens": [...]}. See docs/DATA_FORMATS.md.
[[nodiscard]] core::Result<std::vector<UiScreen>> parse_ui_screens(std::string_view json);

struct UiEvent {
    enum class Type { activated, closed };

    Type type{Type::activated};
    std::string screen;
    std::string element; // Empty for closed.
    std::size_t index{}; // Selected list row.
};

// A filled rectangle, or a sprite when one is set.
struct UiQuad {
    core::RectI destination;
    core::Color color;
    std::optional<SpriteDrawCommand> sprite;
};

// Supplies the texture, source, flips and tint for an image name, for example
// from make_sprite_command. The destination and layer are ignored.
using UiImageLookup =
    std::function<std::optional<SpriteDrawCommand>(std::string_view name)>;

class Ui {
public:
    // Replaces every screen and closes the UI. Changes nothing on failure.
    [[nodiscard]] core::Result<void> load(std::vector<UiScreen> screens);

    // open puts a screen above the current one; change replaces the current one.
    [[nodiscard]] core::Result<void> open(std::string_view screen);
    [[nodiscard]] core::Result<void> change(std::string_view screen);
    void back();
    void close() noexcept;

    [[nodiscard]] bool is_open() const noexcept;
    [[nodiscard]] bool in_transition() const noexcept;
    [[nodiscard]] std::string_view screen() const noexcept;  // Empty when closed.
    [[nodiscard]] std::string_view focused() const noexcept; // Element id.
    [[nodiscard]] std::size_t selected(std::string_view screen, std::string_view list) const noexcept;

    [[nodiscard]] core::Result<void> set_items(
        std::string_view screen, std::string_view list, std::vector<std::string> items);
    [[nodiscard]] core::Result<void> set_text(
        std::string_view screen, std::string_view id, std::string text);
    [[nodiscard]] core::Result<void> set_enabled(
        std::string_view screen, std::string_view id, bool enabled);
    // Whole-number scale of sizes, offsets and text, from 1 to 8.
    [[nodiscard]] core::Result<void> set_scale(int scale);
    [[nodiscard]] int scale() const noexcept;

    // Acts on the actions pressed in this step. Keyboard and gamepad arrive
    // here alike; give the player the menu input context while the UI is open.
    // Call once per simulation step, before end_step().
    [[nodiscard]] std::optional<UiEvent> handle(const InputState& actions);
    // The sound raised by the last handle(), once.
    [[nodiscard]] std::string take_sound() { return std::exchange(sound_, {}); }
    void update(std::chrono::nanoseconds elapsed) noexcept;

    [[nodiscard]] core::Result<std::vector<UiQuad>> quads(
        core::Vec2i screen_size, const UiImageLookup& images = {}) const;

private:
    struct Screen {
        UiScreen definition;
        std::map<std::string, std::size_t, std::less<>> rows; // Per list.
    };
    struct Open {
        std::size_t screen{};
        std::string focus;
    };

    [[nodiscard]] const Screen* find(std::string_view name) const noexcept;
    [[nodiscard]] UiElement* element(std::string_view screen, std::string_view id) noexcept;
    void start_transition() noexcept;
    void repair_focus() noexcept;
    void move_focus(int direction) noexcept;

    std::vector<Screen> screens_;
    std::vector<Open> stack_;
    std::chrono::nanoseconds remaining_{};
    std::string sound_;
    int scale_{1};
};

// Queues the quads. Call after reset_view so that they cover all split views.
[[nodiscard]] core::Result<void> draw_ui(
    PixelArtRenderer& renderer, std::span<const UiQuad> quads, int layer);

} // namespace retroforge::engine
