#pragma once

#include <retroforge/core/result.hpp>
#include <retroforge/engine/ui.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// An option the player cycles through on the "settings" screen.
struct MenuSetting {
    std::string id; // Button on the "settings" screen.
    std::string label;
    std::vector<std::string> values;
    std::size_t selected{}; // Also the default.
};

// Reads {"settings": [...]}, which may share a document with the screens.
[[nodiscard]] core::Result<std::vector<MenuSetting>> parse_menu_settings(std::string_view json);

// Something the game must carry out. The menus start, load and save nothing.
struct MenuRequest {
    enum class Type {
        new_game, continue_game, load_game, save_game, resume,
        quit_to_title, quit, setting_changed
    };

    Type type{Type::new_game};
    std::size_t slot{};  // load_game and save_game.
    std::string setting; // setting_changed: the setting's id.
    std::string value;   // setting_changed: its new value.
};

// Drives the standard menu screens of a Ui: "title", "pause", "settings",
// "load", "save", "game_over" and "credits" (see docs/DATA_FORMATS.md). A game
// may leave out any screen or button. The Ui must outlive this.
class StandardMenus {
public:
    explicit StandardMenus(Ui& ui) : ui_(ui) {}

    // Replaces the settings. Changes nothing on failure.
    [[nodiscard]] core::Result<void> set_settings(std::vector<MenuSetting> settings);
    // One label per save slot; an empty label is an empty slot, which cannot be
    // loaded. "Continue" is enabled while any slot is used.
    void set_slots(std::vector<std::string> labels) { slots_ = std::move(labels); }

    // Acts on an event returned by Ui::handle. Ignores other screens' events.
    [[nodiscard]] std::optional<MenuRequest> handle(const UiEvent& event);
    // Refills the current screen. Call after Ui::handle and after opening one.
    void refresh();

    // The selected values, for the game to store. restore() skips settings and
    // values that no longer exist, and changes nothing if the text is invalid.
    [[nodiscard]] std::string serialize_settings() const;
    [[nodiscard]] core::Result<void> restore_settings(std::string_view json);
    [[nodiscard]] std::string_view value(std::string_view setting) const noexcept;

private:
    Ui& ui_;
    std::vector<MenuSetting> settings_;
    std::vector<std::string> slots_;
    std::string status_;
};

} // namespace retroforge::engine
