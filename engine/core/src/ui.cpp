#include <retroforge/engine/ui.hpp>

#include "ui_font.hpp"

#include <algorithm>
#include <set>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

// Unscaled text metrics and the space left of a label for the cursor.
constexpr int advance = 4;
constexpr int glyph_height = 5;
constexpr int row_height = 8;
constexpr int cursor_width = 6;
constexpr int max_coordinate = 100000;

constexpr core::Color button_color{48, 60, 92, 255};
constexpr core::Color focus_color{112, 92, 170, 255};

core::Result<void> invalid(std::string code, std::string message)
{
    return core::Result<void>::failure(
        {core::ErrorCategory::invalid_argument, std::move(code), std::move(message)});
}

core::Result<void> not_found(const char* code, const char* message)
{
    return core::Result<void>::failure({core::ErrorCategory::not_found, code, message});
}

bool focusable(const UiElement& element) noexcept
{
    return element.enabled &&
           (element.type == UiElementType::button || element.type == UiElementType::list);
}

bool in_range(core::Vec2i value, int lowest) noexcept
{
    return value.x >= lowest && value.y >= lowest &&
           value.x <= max_coordinate && value.y <= max_coordinate;
}

int align(UiAlign anchor, int space) noexcept
{
    if (anchor == UiAlign::center) return space / 2;
    return anchor == UiAlign::end ? space : 0;
}

// Draws one line, dropping the characters that do not fit in width.
void add_text(std::vector<UiQuad>& quads, std::string_view text, int x, int y,
              int width, int scale, core::Color color)
{
    int left = 0;
    for (const char character : text) {
        if (left + 3 * scale > width) break;
        const auto glyph = ui_glyph(character);
        for (int row = 0; row < glyph_height; ++row) {
            for (int column = 0; column < 3; ++column) {
                const int bit = (glyph_height - 1 - row) * 3 + (2 - column);
                if ((glyph >> bit) & 1) {
                    quads.push_back({{x + left + column * scale, y + row * scale, scale, scale},
                                     color, std::nullopt});
                }
            }
        }
        left += advance * scale;
    }
}

} // namespace

core::Result<std::vector<UiScreen>> parse_ui_screens(std::string_view json)
{
    using Json = nlohmann::json;
    using Screens = core::Result<std::vector<UiScreen>>;
    const auto unreadable = [](std::string message) {
        return Screens::failure(
            {core::ErrorCategory::serialization, "ui.invalid_document", std::move(message)});
    };
    const std::map<std::string, UiElementType> types{
        {"panel", UiElementType::panel}, {"text", UiElementType::text},
        {"image", UiElementType::image}, {"button", UiElementType::button},
        {"list", UiElementType::list}};
    const std::map<std::string, UiAlign> aligns{
        {"start", UiAlign::start}, {"center", UiAlign::center}, {"end", UiAlign::end}};

    try {
        const auto document = Json::parse(json);
        std::vector<UiScreen> screens;
        for (const auto& source : document.at("screens")) {
            UiScreen screen;
            screen.name = source.at("name").get<std::string>();
            screen.transition_ms = source.value("transition_ms", 0);
            screen.wrap = source.value("wrap", true);
            screen.cancel = source.value("cancel", true);
            if (source.contains("sounds")) {
                const auto& sounds = source.at("sounds");
                screen.sounds = {sounds.value("move", ""), sounds.value("select", ""),
                                 sounds.value("back", "")};
            }
            for (const auto& entry : source.at("elements")) {
                UiElement element;
                const auto type = types.find(entry.at("type").get<std::string>());
                const auto anchor = entry.value("anchor", Json::array({"start", "start"}));
                const auto x = aligns.find(anchor.at(0).get<std::string>());
                const auto y = aligns.find(anchor.at(1).get<std::string>());
                if (type == types.end() || x == aligns.end() || y == aligns.end()) {
                    return unreadable("Unknown element type or anchor.");
                }
                element.type = type->second;
                element.anchor_x = x->second;
                element.anchor_y = y->second;
                const auto pair = [&](const char* key) {
                    const auto value = entry.value(key, Json::array({0, 0}));
                    return core::Vec2i{value.at(0).get<std::int32_t>(),
                                       value.at(1).get<std::int32_t>()};
                };
                element.offset = pair("offset");
                element.size = pair("size");
                element.id = entry.value("id", "");
                element.text = entry.value("text", "");
                element.image = entry.value("image", "");
                element.items = entry.value("items", std::vector<std::string>{});
                element.target = entry.value("target", "");
                element.back = entry.value("back", false);
                element.enabled = entry.value("enabled", true);
                if (entry.contains("color")) {
                    const auto& color = entry.at("color");
                    std::uint8_t channels[4]{};
                    if (!color.is_array() || color.size() != 4) {
                        return unreadable("A color needs four channels.");
                    }
                    for (std::size_t index = 0; index < 4; ++index) {
                        const auto channel = color[index].get<int>();
                        if (channel < 0 || channel > 255) {
                            return unreadable("A color channel must be 0 to 255.");
                        }
                        channels[index] = static_cast<std::uint8_t>(channel);
                    }
                    element.color = {channels[0], channels[1], channels[2], channels[3]};
                }
                screen.elements.push_back(std::move(element));
            }
            screens.push_back(std::move(screen));
        }
        return Screens::success(std::move(screens));
    } catch (const Json::exception& error) {
        return unreadable(error.what());
    }
}

core::Result<void> Ui::load(std::vector<UiScreen> screens)
{
    std::set<std::string> names;
    for (const auto& screen : screens) {
        if (screen.name.empty() || !names.insert(screen.name).second) {
            return invalid("ui.screen.name_invalid", "Screen names must be unique and not empty.");
        }
        if (screen.transition_ms < 0 || screen.transition_ms > 10000) {
            return invalid("ui.screen.transition_invalid", "A transition is 0 to 10000 ms.");
        }
    }
    for (const auto& screen : screens) {
        std::set<std::string> ids;
        for (const auto& element : screen.elements) {
            const bool interactive = element.type == UiElementType::button ||
                                     element.type == UiElementType::list;
            if ((interactive && element.id.empty()) ||
                (!element.id.empty() && !ids.insert(element.id).second)) {
                return invalid("ui.element.id_invalid",
                               "Buttons and lists need an id that is unique in the screen.");
            }
            const int smallest = element.type == UiElementType::text ? 0 : 1;
            if (!in_range(element.size, smallest) ||
                !in_range(element.offset, -max_coordinate)) {
                return invalid("ui.element.size_invalid", "Element size or offset is invalid.");
            }
            if (!element.target.empty() && !names.contains(element.target)) {
                return invalid("ui.element.target_unknown", "A button opens an unknown screen.");
            }
        }
    }
    close();
    screens_.clear();
    for (auto& screen : screens) {
        screens_.push_back({std::move(screen), {}});
    }
    return core::Result<void>::success();
}

const Ui::Screen* Ui::find(std::string_view name) const noexcept
{
    const auto found = std::find_if(screens_.begin(), screens_.end(),
        [name](const Screen& screen) { return screen.definition.name == name; });
    return found == screens_.end() ? nullptr : &*found;
}

UiElement* Ui::element(std::string_view screen, std::string_view id) noexcept
{
    for (auto& candidate : screens_) {
        if (candidate.definition.name != screen) continue;
        for (auto& element : candidate.definition.elements) {
            if (!id.empty() && element.id == id) return &element;
        }
    }
    return nullptr;
}

core::Result<void> Ui::open(std::string_view screen)
{
    const auto* found = find(screen);
    if (found == nullptr) {
        return not_found("ui.screen.unknown", "UI screen does not exist.");
    }
    stack_.push_back({static_cast<std::size_t>(found - screens_.data()), {}});
    repair_focus();
    start_transition();
    return core::Result<void>::success();
}

core::Result<void> Ui::change(std::string_view screen)
{
    if (find(screen) == nullptr) {
        return not_found("ui.screen.unknown", "UI screen does not exist.");
    }
    if (!stack_.empty()) stack_.pop_back();
    return open(screen);
}

void Ui::back()
{
    if (stack_.empty()) return;
    stack_.pop_back();
    if (stack_.empty()) {
        remaining_ = {};
        return;
    }
    repair_focus();
    start_transition();
}

void Ui::close() noexcept
{
    stack_.clear();
    remaining_ = {};
}

bool Ui::is_open() const noexcept { return !stack_.empty(); }
bool Ui::in_transition() const noexcept { return remaining_.count() > 0; }
int Ui::scale() const noexcept { return scale_; }

std::string_view Ui::screen() const noexcept
{
    return stack_.empty() ? std::string_view{}
                          : screens_[stack_.back().screen].definition.name;
}

std::string_view Ui::focused() const noexcept
{
    return stack_.empty() ? std::string_view{} : std::string_view{stack_.back().focus};
}

std::size_t Ui::selected(std::string_view screen, std::string_view list) const noexcept
{
    const auto* found = find(screen);
    if (found == nullptr) return 0;
    const auto row = found->rows.find(list);
    return row == found->rows.end() ? 0 : row->second;
}

core::Result<void> Ui::set_items(
    std::string_view screen, std::string_view list, std::vector<std::string> items)
{
    auto* target = element(screen, list);
    if (target == nullptr || target->type != UiElementType::list) {
        return not_found("ui.list.unknown", "UI list does not exist.");
    }
    target->items = std::move(items);
    for (auto& candidate : screens_) {
        if (candidate.definition.name != screen) continue;
        const auto row = candidate.rows.find(list);
        if (row != candidate.rows.end()) {
            row->second = target->items.empty()
                ? 0 : std::min(row->second, target->items.size() - 1);
        }
    }
    return core::Result<void>::success();
}

core::Result<void> Ui::set_text(std::string_view screen, std::string_view id, std::string text)
{
    auto* target = element(screen, id);
    if (target == nullptr) {
        return not_found("ui.element.unknown", "UI element does not exist.");
    }
    target->text = std::move(text);
    return core::Result<void>::success();
}

core::Result<void> Ui::set_enabled(std::string_view screen, std::string_view id, bool enabled)
{
    auto* target = element(screen, id);
    if (target == nullptr) {
        return not_found("ui.element.unknown", "UI element does not exist.");
    }
    target->enabled = enabled;
    repair_focus();
    return core::Result<void>::success();
}

core::Result<void> Ui::set_scale(int scale)
{
    if (scale < 1 || scale > 8) {
        return invalid("ui.scale_invalid", "UI scale must be 1 to 8.");
    }
    scale_ = scale;
    return core::Result<void>::success();
}

void Ui::start_transition() noexcept
{
    remaining_ = std::chrono::milliseconds(
        screens_[stack_.back().screen].definition.transition_ms);
}

// Keeps the focus if it is still usable, and otherwise takes the first one.
void Ui::repair_focus() noexcept
{
    if (stack_.empty()) return;
    auto& focus = stack_.back().focus;
    const auto& elements = screens_[stack_.back().screen].definition.elements;
    const UiElement* first = nullptr;
    for (const auto& element : elements) {
        if (!focusable(element)) continue;
        if (element.id == focus) return;
        if (first == nullptr) first = &element;
    }
    focus = first == nullptr ? std::string{} : first->id;
}

void Ui::move_focus(int direction) noexcept
{
    std::vector<const UiElement*> order;
    std::size_t current = 0;
    for (const auto& element : screens_[stack_.back().screen].definition.elements) {
        if (!focusable(element)) continue;
        if (element.id == stack_.back().focus) current = order.size();
        order.push_back(&element);
    }
    if (order.empty()) return;
    const bool at_end = direction > 0 ? current + 1 == order.size() : current == 0;
    if (at_end && !screens_[stack_.back().screen].definition.wrap) return;
    const std::size_t step = direction > 0 ? 1 : order.size() - 1;
    stack_.back().focus = order[(current + step) % order.size()]->id;
}

std::optional<UiEvent> Ui::handle(const InputState& actions)
{
    sound_.clear();
    if (stack_.empty() || in_transition()) return std::nullopt;

    const std::string name{screen()};
    // Copied, because back() and open() change the current screen.
    const UiSounds sounds = screens_[stack_.back().screen].definition.sounds;
    if (actions.pressed(Action::cancel) && screens_[stack_.back().screen].definition.cancel) {
        sound_ = sounds.back;
        back();
        if (stack_.empty()) return UiEvent{UiEvent::Type::closed, name, {}, 0};
        return std::nullopt;
    }

    auto& current = screens_[stack_.back().screen];
    auto* focus = element(name, stack_.back().focus);
    const bool is_list = focus != nullptr && focus->type == UiElementType::list;
    const bool up = actions.pressed(Action::move_up);
    const bool down = actions.pressed(Action::move_down);

    // Up and down move through a list's rows and leave it at either end.
    if (up || down) {
        if (is_list) {
            auto& row = current.rows[focus->id];
            if (up && row > 0) {
                --row;
                sound_ = sounds.move;
                return std::nullopt;
            }
            if (down && row + 1 < focus->items.size()) {
                ++row;
                sound_ = sounds.move;
                return std::nullopt;
            }
        }
        const auto before = stack_.back().focus;
        move_focus(down ? 1 : -1);
        if (stack_.back().focus != before) sound_ = sounds.move;
        return std::nullopt;
    }
    if (actions.pressed(Action::move_left) || actions.pressed(Action::move_right)) {
        const auto before = stack_.back().focus;
        move_focus(actions.pressed(Action::move_right) ? 1 : -1);
        if (stack_.back().focus != before) sound_ = sounds.move;
        return std::nullopt;
    }

    if (!actions.pressed(Action::confirm) || focus == nullptr ||
        (is_list && focus->items.empty())) {
        return std::nullopt;
    }
    UiEvent event{UiEvent::Type::activated, name, focus->id,
                  is_list ? selected(name, focus->id) : 0};
    sound_ = sounds.select;
    if (!is_list && focus->back) {
        back();
    } else if (!is_list && !focus->target.empty()) {
        // load() checked that the screen exists.
        static_cast<void>(open(focus->target));
    }
    return event;
}

void Ui::update(std::chrono::nanoseconds elapsed) noexcept
{
    if (elapsed.count() > 0) {
        remaining_ -= std::min(remaining_, elapsed);
    }
}

core::Result<std::vector<UiQuad>> Ui::quads(
    core::Vec2i screen_size, const UiImageLookup& images) const
{
    using Quads = core::Result<std::vector<UiQuad>>;
    std::vector<UiQuad> quads;
    if (stack_.empty()) return Quads::success(std::move(quads));
    if (!in_range(screen_size, 1)) {
        return Quads::failure({core::ErrorCategory::invalid_argument, "ui.screen_size_invalid",
                               "The screen size must be positive."});
    }

    const auto& current = screens_[stack_.back().screen];
    const int scale = scale_;
    for (const auto& element : current.definition.elements) {
        core::Vec2i size = element.size * scale;
        if (element.size.x == 0) {
            size.x = static_cast<int>(element.text.size()) * advance * scale;
        }
        if (element.size.y == 0) size.y = glyph_height * scale;
        const int x = align(element.anchor_x, screen_size.x - size.x) + element.offset.x * scale;
        const int y = align(element.anchor_y, screen_size.y - size.y) + element.offset.y * scale;
        const bool focus = !element.id.empty() && element.id == stack_.back().focus;
        const int label_x = x + cursor_width * scale;
        const int label_width = size.x - cursor_width * scale;

        switch (element.type) {
        case UiElementType::panel:
            quads.push_back({{x, y, size.x, size.y}, element.color, std::nullopt});
            break;
        case UiElementType::text:
            add_text(quads, element.text, x, y, size.x, scale, element.color);
            break;
        case UiElementType::image: {
            auto sprite = images ? images(element.image) : std::nullopt;
            if (!sprite) {
                return Quads::failure({core::ErrorCategory::not_found, "ui.image.unknown",
                                       "No image for name: " + element.image});
            }
            sprite->destination = {x, y, size.x, size.y};
            quads.push_back({sprite->destination, element.color, sprite});
            break;
        }
        case UiElementType::button: {
            quads.push_back({{x, y, size.x, size.y},
                             focus ? focus_color : button_color, std::nullopt});
            auto color = element.color;
            if (!element.enabled) color.alpha /= 3;
            const int text_y = y + (size.y - glyph_height * scale) / 2;
            if (focus) add_text(quads, ">", x + scale, text_y, size.x, scale, color);
            add_text(quads, element.text, label_x, text_y, label_width, scale, color);
            break;
        }
        case UiElementType::list: {
            quads.push_back({{x, y, size.x, size.y}, button_color, std::nullopt});
            const auto rows = static_cast<std::size_t>(element.size.y / row_height);
            const auto row = selected(current.definition.name, element.id);
            // Scroll just far enough to show the selection.
            const std::size_t first = rows > 0 && row >= rows ? row - rows + 1 : 0;
            for (std::size_t index = first;
                 index < element.items.size() && index - first < rows; ++index) {
                const int top = y + static_cast<int>(index - first) * row_height * scale;
                if (index == row) {
                    if (focus) {
                        quads.push_back({{x, top, size.x, row_height * scale},
                                         focus_color, std::nullopt});
                    }
                    add_text(quads, ">", x + scale, top + scale, size.x, scale, element.color);
                }
                add_text(quads, element.items[index], label_x, top + scale,
                         label_width, scale, element.color);
            }
            break;
        }
        }
    }

    // The new screen fades in from black.
    const std::chrono::nanoseconds length =
        std::chrono::milliseconds(current.definition.transition_ms);
    if (remaining_.count() > 0 && length.count() > 0) {
        const auto alpha = static_cast<std::uint8_t>(255 * remaining_.count() / length.count());
        quads.push_back({{0, 0, screen_size.x, screen_size.y}, {0, 0, 0, alpha}, std::nullopt});
    }
    return Quads::success(std::move(quads));
}

core::Result<void> draw_ui(PixelArtRenderer& renderer, std::span<const UiQuad> quads, int layer)
{
    for (const auto& quad : quads) {
        if (quad.sprite) {
            auto command = *quad.sprite;
            command.layer = layer;
            if (const auto drawn = renderer.draw_sprite(command); !drawn) return drawn;
        } else if (const auto drawn =
                       renderer.draw_rectangle(quad.destination, quad.color, layer);
                   !drawn) {
            return drawn;
        }
    }
    return core::Result<void>::success();
}

} // namespace retroforge::engine
