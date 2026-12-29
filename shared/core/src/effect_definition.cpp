#include <retroforge/core/effect_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <array>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

constexpr std::array<const char*, 3> timings{"immediate", "timed", "periodic"};
constexpr std::array<const char*, 2> polarities{"beneficial", "harmful"};
constexpr std::array<const char*, 4> stackings{"stack", "refresh", "replace", "reject"};
constexpr std::array<const char*, 4> phases{"apply", "tick", "expire", "remove"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_effect_data", std::move(message)};
}

Result<void> reject(const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, "invalid_effect", message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool in_range(std::int64_t amount) {
    return amount >= -max_effect_amount && amount <= max_effect_amount;
}

template <typename Enum, std::size_t Size>
bool known(Enum value, const std::array<const char*, Size>& names) {
    return static_cast<std::size_t>(value) < names.size();
}

template <typename Enum, std::size_t Size>
bool read_name(const Json& object, const char* key, const std::array<const char*, Size>& names,
               Enum& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    const auto text = it->template get<std::string>();
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (text == names[index]) {
            output = static_cast<Enum>(index);
            return true;
        }
    }
    return false;
}

// An absent field keeps its default.
bool read_number(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

bool read_amount(const Json& value, std::int64_t& output) {
    if (!value.is_number_integer() ||
        (value.is_number_unsigned() &&
         value.get<std::uint64_t>() > static_cast<std::uint64_t>(max_effect_amount))) {
        return false;
    }
    output = value.get<std::int64_t>();
    return true;
}

bool read_effect(const Json& object, EffectData& data) {
    if (!object.is_object() || !read_name(object, "timing", timings, data.timing) ||
        !read_name(object, "polarity", polarities, data.polarity) ||
        !read_name(object, "stacking", stackings, data.stacking) ||
        !read_number(object, "duration_ms", data.duration_ms) ||
        !read_number(object, "interval_ms", data.interval_ms) ||
        !read_number(object, "max_stacks", data.max_stacks)) {
        return false;
    }
    if (object.contains("dispellable")) {
        if (!object["dispellable"].is_boolean()) return false;
        data.dispellable = object["dispellable"].get<bool>();
    }
    if (object.contains("group")) {
        if (!object["group"].is_string()) return false;
        data.group = object["group"].get<std::string>();
    }
    if (object.contains("modifiers")) {
        if (!object["modifiers"].is_object()) return false;
        for (const auto& [name, value] : object["modifiers"].items()) {
            if (!read_amount(value, data.modifiers[name])) return false;
        }
    }
    if (object.contains("actions")) {
        if (!object["actions"].is_array()) return false;
        for (const auto& entry : object["actions"]) {
            EffectAction action;
            if (!entry.is_object() || !read_name(entry, "phase", phases, action.phase) ||
                !entry.contains("type") || !entry["type"].is_string() ||
                !entry.contains("amount") || !read_amount(entry["amount"], action.amount)) {
                return false;
            }
            action.type = entry["type"].get<std::string>();
            if (entry.contains("name")) {
                if (!entry["name"].is_string()) return false;
                action.name = entry["name"].get<std::string>();
            }
            data.actions.push_back(std::move(action));
        }
    }
    return true;
}

} // namespace

Result<void> EffectDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::effect_definition) {
        return Result<void>::failure({ErrorCategory::invalid_argument, "invalid_asset_kind",
                                      "An effect must have the effect_definition kind."});
    }
    if (!known(data_.timing, timings) || !known(data_.polarity, polarities) ||
        !known(data_.stacking, stackings)) {
        return reject("An effect setting is unknown.");
    }
    if (data_.max_stacks == 0 || data_.max_stacks > max_effect_stacks ||
        (data_.stacking != EffectStacking::stack && data_.max_stacks != 1)) {
        return reject("Only stacking effects have more than one stack.");
    }
    const bool immediate = data_.timing == EffectTiming::immediate;
    const bool periodic = data_.timing == EffectTiming::periodic;
    if (immediate && (data_.duration_ms != 0 || !data_.modifiers.empty() ||
                      !data_.group.empty() || data_.max_stacks != 1 || data_.actions.empty())) {
        return reject("An immediate effect only has apply actions.");
    }
    if (periodic ? data_.interval_ms < min_effect_interval_ms : data_.interval_ms != 0) {
        return reject("The interval does not fit the timing.");
    }
    if (periodic && data_.duration_ms != 0 && data_.duration_ms < data_.interval_ms) {
        return reject("The effect would expire before its first tick.");
    }
    for (const auto& [name, amount] : data_.modifiers) {
        if (blank(name) || !in_range(amount)) return reject("A modifier is invalid.");
    }
    bool ticks = false;
    for (const auto& action : data_.actions) {
        if (!known(action.phase, phases) || blank(action.type) || !in_range(action.amount)) {
            return reject("An action is invalid.");
        }
        if ((immediate && action.phase != EffectPhase::apply) ||
            (!periodic && action.phase == EffectPhase::tick) ||
            (data_.duration_ms == 0 && action.phase == EffectPhase::expire)) {
            return reject("An action would never run.");
        }
        ticks = ticks || action.phase == EffectPhase::tick;
    }
    if (periodic && !ticks) return reject("A periodic effect needs a tick action.");
    return Result<void>::success();
}

Result<std::shared_ptr<const EffectDefinition>> find_effect_definition(
    const AssetRegistry& registry, const AssetId& id) {
    using Found = Result<std::shared_ptr<const EffectDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto typed = std::dynamic_pointer_cast<const EffectDefinition>(asset.value());
    if (!typed) {
        return Found::failure({ErrorCategory::invalid_argument, "not_an_effect",
                               "The asset is not an effect definition."});
    }
    return Found::success(std::move(typed));
}

ValidationResult EffectDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* effect = dynamic_cast<const EffectDefinition*>(&asset);
    if (!effect || !asset.metadata().validate()) return result; // Reported elsewhere.
    if (const auto valid = effect->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.effect." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = asset.id();
        message.object_type = "EffectDefinition";
        result.add(std::move(message));
    }
    return result;
}

AssetKind JsonEffectDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::effect_definition;
}

Result<std::string> JsonEffectDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* effect = dynamic_cast<const EffectDefinition*>(&definition);
    if (!effect || !effect->validate()) {
        return Result<std::string>::failure(unreadable("The asset is not a valid effect."));
    }
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.serialize(definition);
    if (!envelope) return envelope;
    const auto& data = effect->data();
    Json actions = Json::array();
    for (const auto& action : data.actions) {
        actions.push_back({{"phase", phases[static_cast<std::size_t>(action.phase)]},
                           {"type", action.type},
                           {"name", action.name},
                           {"amount", action.amount}});
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["effect"] = {
        {"timing", timings[static_cast<std::size_t>(data.timing)]},
        {"polarity", polarities[static_cast<std::size_t>(data.polarity)]},
        {"stacking", stackings[static_cast<std::size_t>(data.stacking)]},
        {"duration_ms", data.duration_ms},
        {"interval_ms", data.interval_ms},
        {"max_stacks", data.max_stacks},
        {"dispellable", data.dispellable},
        {"group", data.group},
        {"modifiers", data.modifiers},
        {"actions", std::move(actions)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Effect text is not valid UTF-8."));
    }
}

Result<Definition> JsonEffectDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    EffectData data;
    if (!asset.contains("effect") || !read_effect(asset["effect"], data)) {
        return Result<Definition>::failure(unreadable("An effect field is missing or invalid."));
    }
    auto effect = std::make_shared<EffectDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = effect->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(effect));
}

} // namespace retroforge::core
