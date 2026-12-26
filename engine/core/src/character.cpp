#include <retroforge/engine/character.hpp>

#include <algorithm>
#include <array>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Json = nlohmann::ordered_json;
using Done = core::Result<void>;
using Made = core::Result<std::unique_ptr<Character>>;

// In enum order.
constexpr std::array<std::string_view, 4> control_names{"inactive", "human", "ai", "scripted"};
constexpr std::array<std::string_view, 3> ai_names{"idle", "follow", "stay"};

Done reject(const char* code, const char* message) {
    return Done::failure({core::ErrorCategory::invalid_argument, code, message});
}

core::Error unreadable(const char* message) {
    return {core::ErrorCategory::serialization, "character.invalid_document", message};
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool read_id(const Json& value, core::AssetId& output) {
    if (!value.is_string()) return false;
    const auto id = core::AssetId::parse(value.get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read_u32(const Json& value, std::uint32_t& output) {
    if (!value.is_number_unsigned() ||
        value.get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = value.get<std::uint32_t>();
    return true;
}

template <typename Enum, std::size_t Size>
bool read_enum(const Json& value, const std::array<std::string_view, Size>& names,
               Enum& output) {
    if (!value.is_string()) return false;
    const auto name = std::find(names.begin(), names.end(), value.get<std::string>());
    if (name == names.end()) return false;
    output = static_cast<Enum>(name - names.begin());
    return true;
}

bool read_statistics(const Json& value, core::EquipmentStats& output) {
    if (!value.is_object()) return false;
    for (const auto& [name, number] : value.items()) {
        if (blank(name) || !number.is_number_integer() ||
            (number.is_number_unsigned() &&
             number.get<std::uint64_t>() >
                 static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))) {
            return false;
        }
        output[name] = number.get<std::int64_t>();
    }
    return true;
}

} // namespace

Character::Character(const core::AssetRegistry& registry,
                     std::shared_ptr<const core::CharacterDefinition> definition,
                     const core::AssetId& instance_id)
    : definition_(std::move(definition)),
      instance_id_(instance_id),
      inventory_(registry),
      equipment_(registry, *definition_->layout_id()),
      statistics_(definition_->data().statistics),
      health_(definition_->data().max_health),
      capabilities_(definition_->data().movement_capabilities) {
    ai_.behavior = definition_->data().behavior;
}

Made Character::create(const core::AssetRegistry& registry, const core::AssetId& definition_id) {
    const auto asset = registry.find(definition_id);
    if (!asset) return Made::failure(asset.error());
    auto definition = std::dynamic_pointer_cast<const core::CharacterDefinition>(asset.value());
    if (!definition) {
        return Made::failure({core::ErrorCategory::invalid_argument, "character.not_a_character",
                              "The asset is not a character definition."});
    }
    if (const auto valid = definition->validate(); !valid) return Made::failure(valid.error());
    const auto layout_asset = registry.find(*definition->layout_id());
    if (!layout_asset) return Made::failure(layout_asset.error());
    const auto layout =
        std::dynamic_pointer_cast<const core::EquipmentLayout>(layout_asset.value());
    if (!layout) {
        return Made::failure({core::ErrorCategory::invalid_argument, "character.not_a_layout",
                              "The layout asset is not a layout."});
    }
    if (const auto valid = layout->validate(); !valid) return Made::failure(valid.error());
    const auto id = core::AssetId::generate();
    if (!id) return Made::failure(id.error());

    std::unique_ptr<Character> made(
        new Character(registry, std::move(definition), id.value()));
    const core::CharacterData& data = made->definition().data();
    InventoryLimits limits;
    if (data.max_stacks != 0) limits.max_stacks = data.max_stacks;
    if (data.max_weight != 0) limits.max_weight = data.max_weight;
    if (const auto set = made->inventory_.set_limits(std::move(limits)); !set) {
        return Made::failure(set.error());
    }
    return Made::success(std::move(made));
}

core::Result<std::string> Character::serialize() const {
    using Text = core::Result<std::string>;
    // Refuses to write a save that could not be restored.
    for (const auto& [slot, worn] : equipment_.items()) {
        if (inventory_.find(worn.instance_id) != nullptr) {
            return Text::failure(unreadable("An item instance is both worn and held."));
        }
    }
    const auto inventory = inventory_.serialize();
    if (!inventory) return inventory;
    const auto equipment = equipment_.serialize();
    if (!equipment) return equipment;
    const Json document = {
        {"format_version", 1},
        {"character",
         {{"instance_id", instance_id_.to_string()},
          {"definition_id", definition_->id().to_string()},
          {"statistics", statistics_},
          {"health", health_},
          {"movement_capabilities", capabilities_},
          {"available", available_},
          {"control", control_names[static_cast<std::size_t>(control_)]},
          {"ai",
           {{"mode", ai_names[static_cast<std::size_t>(ai_.mode)]},
            {"behavior", ai_.behavior},
            {"follow_target",
             ai_.follow_target.is_null() ? std::string{} : ai_.follow_target.to_string()}}},
          {"inventory", Json::parse(inventory.value())},
          {"equipment", Json::parse(equipment.value())}}}};
    try {
        return Text::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Text::failure(unreadable("Text is not valid UTF-8."));
    }
}

Made Character::restore(const core::AssetRegistry& registry, std::string_view serialized) {
    const auto bad = [] {
        return Made::failure(unreadable("The character document is invalid."));
    };
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("character")) {
        return bad();
    }
    const Json& saved = document["character"];
    if (!saved.is_object()) return bad();
    for (const char* key : {"instance_id", "definition_id", "statistics", "health",
                            "movement_capabilities", "available", "control", "ai", "inventory",
                            "equipment"}) {
        if (!saved.contains(key)) return bad();
    }
    const Json& ai = saved["ai"];
    if (!ai.is_object() || !ai.contains("mode") || !ai.contains("behavior") ||
        !ai["behavior"].is_string() || !ai.contains("follow_target") ||
        !ai["follow_target"].is_string()) {
        return bad();
    }
    core::AssetId instance_id;
    core::AssetId definition_id;
    core::EquipmentStats statistics;
    std::uint32_t health{};
    std::uint32_t capabilities{};
    CharacterControl control{};
    CharacterAiState state;
    state.behavior = ai["behavior"].get<std::string>();
    if (!read_id(saved["instance_id"], instance_id) || instance_id.is_null() ||
        !read_id(saved["definition_id"], definition_id) ||
        !read_statistics(saved["statistics"], statistics) ||
        !read_u32(saved["health"], health) ||
        !read_u32(saved["movement_capabilities"], capabilities) ||
        !saved["available"].is_boolean() ||
        !read_enum(saved["control"], control_names, control) ||
        !read_enum(ai["mode"], ai_names, state.mode) ||
        (ai["follow_target"] != "" && !read_id(ai["follow_target"], state.follow_target))) {
        return bad();
    }

    auto created = create(registry, definition_id);
    if (!created) return created;
    Character& made = *created.value();
    made.instance_id_ = instance_id;
    made.statistics_ = std::move(statistics);
    if (const auto set = made.set_health(health); !set) return Made::failure(set.error());
    if (const auto set = made.set_movement_capabilities(capabilities); !set) {
        return Made::failure(set.error());
    }
    made.available_ = saved["available"].get<bool>();
    made.control_ = control;
    if (const auto set = made.set_ai_state(std::move(state)); !set) {
        return Made::failure(set.error());
    }
    // The document parsed, so its text is valid UTF-8 and dump() cannot throw.
    if (const auto loaded = made.inventory_.load(saved["inventory"].dump()); !loaded) {
        return Made::failure(loaded.error());
    }
    if (const auto loaded = made.equipment_.load(saved["equipment"].dump(), made.inventory_);
        !loaded) {
        return Made::failure(loaded.error());
    }
    return created;
}

core::Result<void> Character::set_statistic(const std::string& name, std::int64_t value) {
    if (blank(name)) return reject("character.invalid_statistic", "The name is blank.");
    statistics_[name] = value;
    return Done::success();
}

core::Result<core::EquipmentStats> Character::statistics() const {
    using Stats = core::Result<core::EquipmentStats>;
    using Limits = std::numeric_limits<std::int64_t>;
    const auto summary = equipment_.summary();
    if (!summary) return Stats::failure(summary.error());
    core::EquipmentStats totals = statistics_;
    for (const auto& [name, value] : summary.value().modifiers) {
        auto& total = totals[name];
        if (value > 0 && total > Limits::max() - value) {
            total = Limits::max();
        } else if (value < 0 && total < Limits::min() - value) {
            total = Limits::min();
        } else {
            total += value;
        }
    }
    return Stats::success(std::move(totals));
}

core::Result<void> Character::set_health(std::uint32_t health) {
    if (health > max_health()) {
        return reject("character.invalid_health", "Health is above the maximum.");
    }
    health_ = health;
    return Done::success();
}

core::Result<void> Character::set_movement_capabilities(std::uint32_t capabilities) {
    if ((capabilities & ~core::movement_capability::all) != 0) {
        return reject("character.invalid_movement", "Unknown movement capability.");
    }
    capabilities_ = capabilities;
    return Done::success();
}

bool Character::can_interact(std::string_view interaction) const noexcept {
    const auto& names = definition_->data().interactions;
    return std::find(names.begin(), names.end(), interaction) != names.end();
}

core::Result<void> Character::set_ai_state(CharacterAiState state) {
    if ((state.mode == CharacterAiMode::follow) == state.follow_target.is_null() ||
        state.follow_target == instance_id_) {
        return reject("character.invalid_ai_state",
                      "Only following needs a target, which must be another character.");
    }
    ai_ = std::move(state);
    return Done::success();
}

core::Result<MovementCommand> control_character(const Character& character,
                                                CharacterController& controller) {
    using Command = core::Result<MovementCommand>;
    if (!character.available() || character.control() == CharacterControl::inactive ||
        character.control() != controller.source()) {
        return Command::failure({core::ErrorCategory::invalid_argument,
                                 "character.not_controllable",
                                 "This controller cannot control the character now."});
    }
    return Command::success(controller.command(character));
}

} // namespace retroforge::engine
