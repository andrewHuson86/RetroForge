#include <retroforge/engine/menus.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Json = nlohmann::json;

core::Error unreadable(std::string message)
{
    return {core::ErrorCategory::serialization, "menus.invalid_document", std::move(message)};
}

} // namespace

core::Result<std::vector<MenuSetting>> parse_menu_settings(std::string_view json)
{
    using Settings = core::Result<std::vector<MenuSetting>>;
    try {
        std::vector<MenuSetting> settings;
        const auto document = Json::parse(json);
        for (const auto& source : document.at("settings")) {
            MenuSetting setting;
            setting.id = source.at("id").get<std::string>();
            setting.label = source.at("label").get<std::string>();
            setting.values = source.at("values").get<std::vector<std::string>>();
            const auto initial = source.value("default", std::string{});
            if (!initial.empty()) {
                const auto found = std::find(setting.values.begin(), setting.values.end(), initial);
                if (found == setting.values.end()) {
                    return Settings::failure(unreadable("A default is not one of the values."));
                }
                setting.selected = static_cast<std::size_t>(found - setting.values.begin());
            }
            settings.push_back(std::move(setting));
        }
        return Settings::success(std::move(settings));
    } catch (const Json::exception& error) {
        return Settings::failure(unreadable(error.what()));
    }
}

core::Result<void> StandardMenus::set_settings(std::vector<MenuSetting> settings)
{
    std::set<std::string> ids;
    for (const auto& setting : settings) {
        if (setting.id.empty() || !ids.insert(setting.id).second || setting.values.empty() ||
            setting.selected >= setting.values.size()) {
            return core::Result<void>::failure(
                {core::ErrorCategory::invalid_argument, "menus.setting_invalid",
                 "A setting needs a unique id and a selected value."});
        }
    }
    settings_ = std::move(settings);
    return core::Result<void>::success();
}

std::optional<MenuRequest> StandardMenus::handle(const UiEvent& event)
{
    using Type = MenuRequest::Type;
    status_.clear();
    const auto& screen = event.screen;
    const auto& element = event.element;
    const auto request = [](Type type, std::size_t slot = 0) {
        return MenuRequest{type, slot, {}, {}};
    };
    // Leaving the menus for the game.
    const auto start = [&](Type type, std::size_t slot = 0) {
        ui_.close();
        return request(type, slot);
    };

    if (event.type == UiEvent::Type::closed) {
        if (screen == "pause") return request(Type::resume);
        return std::nullopt;
    }
    if (screen == "title" || screen == "pause" || screen == "game_over") {
        if (element == "new_game") return start(Type::new_game);
        if (element == "continue") return start(Type::continue_game);
        if (element == "resume") return start(Type::resume);
        if (element == "quit") return request(Type::quit);
        if (element == "quit_title") {
            ui_.close();
            static_cast<void>(ui_.open("title")); // A game may have no title.
            return request(Type::quit_to_title);
        }
    } else if (screen == "load" && element == "slots") {
        if (event.index >= slots_.size() || slots_[event.index].empty()) {
            status_ = "Empty slot.";
            return std::nullopt;
        }
        return start(Type::load_game, event.index);
    } else if (screen == "save" && element == "slots") {
        if (event.index < slots_.size()) return request(Type::save_game, event.index);
    } else if (screen == "settings") {
        for (auto& setting : settings_) {
            if (setting.id != element) continue;
            setting.selected = (setting.selected + 1) % setting.values.size();
            return MenuRequest{Type::setting_changed, 0, setting.id,
                               setting.values[setting.selected]};
        }
    }
    return std::nullopt;
}

void StandardMenus::refresh()
{
    // Screens and elements are optional, so missing ones are not errors.
    const bool saved = std::any_of(slots_.begin(), slots_.end(),
        [](const std::string& label) { return !label.empty(); });
    for (const char* screen : {"title", "game_over"}) {
        static_cast<void>(ui_.set_enabled(screen, "continue", saved));
    }
    // A refusal is not shown again once its screen has been left.
    if (ui_.screen() != "load" && ui_.screen() != "save") status_.clear();
    std::vector<std::string> rows;
    for (std::size_t index = 0; index < slots_.size(); ++index) {
        rows.push_back(std::to_string(index + 1) + " " +
                       (slots_[index].empty() ? "Empty" : slots_[index]));
    }
    for (const char* screen : {"load", "save"}) {
        static_cast<void>(ui_.set_items(screen, "slots", rows));
        static_cast<void>(ui_.set_text(screen, "status", status_));
    }
    for (const auto& setting : settings_) {
        static_cast<void>(ui_.set_text(
            "settings", setting.id, setting.label + ": " + setting.values[setting.selected]));
    }
}

std::string StandardMenus::serialize_settings() const
{
    Json values = Json::object();
    for (const auto& setting : settings_) values[setting.id] = setting.values[setting.selected];
    return Json{{"format_version", 1}, {"values", values}}.dump();
}

core::Result<void> StandardMenus::restore_settings(std::string_view json)
{
    try {
        const auto document = Json::parse(json);
        if (document.at("format_version") != 1) {
            return core::Result<void>::failure(unreadable("Unknown format version."));
        }
        const auto values = document.at("values").get<std::map<std::string, std::string>>();
        for (auto& setting : settings_) {
            const auto stored = values.find(setting.id);
            if (stored == values.end()) continue;
            const auto found =
                std::find(setting.values.begin(), setting.values.end(), stored->second);
            if (found != setting.values.end()) {
                setting.selected = static_cast<std::size_t>(found - setting.values.begin());
            }
        }
        return core::Result<void>::success();
    } catch (const Json::exception& error) {
        return core::Result<void>::failure(unreadable(error.what()));
    }
}

std::string_view StandardMenus::value(std::string_view setting) const noexcept
{
    for (const auto& candidate : settings_) {
        if (candidate.id == setting) return candidate.values[candidate.selected];
    }
    return {};
}

} // namespace retroforge::engine
