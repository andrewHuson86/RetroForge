#include <retroforge/core/progression_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_progression", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool valid_reward(const LevelReward& reward) {
    if (blank(reward.id) || blank(reward.type)) return false;
    if (reward.type == "skill_points" || reward.type == "currency") {
        if (reward.amount <= 0) return false;
        return reward.type == "skill_points" || !reward.target.is_null();
    }
    if (reward.type == "item") {
        return !reward.target.is_null() && reward.amount > 0 &&
               reward.amount <= std::numeric_limits<std::uint32_t>::max();
    }
    if (reward.type == "spell_timed" || reward.type == "spell_charges") {
        return !reward.target.is_null() && reward.amount > 0 &&
               reward.amount <= std::numeric_limits<std::uint32_t>::max();
    }
    if (reward.type == "statistic") return !blank(reward.key) && reward.amount != 0;
    if (reward.type == "reputation") return !reward.target.is_null() && reward.amount != 0;
    return true; // The registered handler decides.
}

bool read_integer(const Json& value, std::int64_t& output) {
    if (!value.is_number_integer() ||
        (value.is_number_unsigned() &&
         value.get<std::uint64_t>() >
             static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))) {
        return false;
    }
    output = value.get<std::int64_t>();
    return true;
}

bool read_data(const Json& object, ProgressionData& data) {
    if (!object.is_object() || !object.contains("thresholds") ||
        !object["thresholds"].is_array() || !object.contains("overflow")) {
        return false;
    }
    for (const auto& entry : object["thresholds"]) {
        std::int64_t threshold{};
        if (!read_integer(entry, threshold)) return false;
        data.thresholds.push_back(threshold);
    }
    if (object["overflow"] == "keep") {
        data.overflow = ProgressionOverflow::keep;
    } else if (object["overflow"] != "discard") {
        return false;
    }
    if (object.contains("awards")) {
        if (!object["awards"].is_object()) return false;
        for (const auto& [name, value] : object["awards"].items()) {
            if (!read_integer(value, data.awards[name])) return false;
        }
    }
    if (!object.contains("rewards")) return true;
    if (!object["rewards"].is_array()) return false;
    for (const auto& entry : object["rewards"]) {
        LevelReward reward;
        std::int64_t level{};
        if (!entry.is_object() || !entry.contains("id") || !entry["id"].is_string() ||
            !entry.contains("type") || !entry["type"].is_string() || !entry.contains("level") ||
            !read_integer(entry["level"], level) || level < 0 ||
            level > std::numeric_limits<std::uint32_t>::max()) {
            return false;
        }
        reward.id = entry["id"].get<std::string>();
        reward.type = entry["type"].get<std::string>();
        reward.level = static_cast<std::uint32_t>(level);
        if (entry.contains("target")) {
            if (!entry["target"].is_string()) return false;
            const auto id = AssetId::parse(entry["target"].get<std::string>());
            if (!id) return false;
            reward.target = id.value();
        }
        if (entry.contains("key")) {
            if (!entry["key"].is_string()) return false;
            reward.key = entry["key"].get<std::string>();
        }
        if (entry.contains("amount") && !read_integer(entry["amount"], reward.amount)) {
            return false;
        }
        data.rewards.push_back(std::move(reward));
    }
    return true;
}

} // namespace

std::uint32_t ProgressionDefinition::level_at(std::int64_t experience) const noexcept {
    const auto above =
        std::upper_bound(data_.thresholds.begin(), data_.thresholds.end(), experience);
    return static_cast<std::uint32_t>(above - data_.thresholds.begin()) + 1;
}

Result<void> ProgressionDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::progression_definition) {
        return reject("invalid_asset_kind",
                      "A progression definition must have the progression_definition kind.");
    }
    if (data_.overflow != ProgressionOverflow::discard &&
        data_.overflow != ProgressionOverflow::keep) {
        return reject("invalid_progression_overflow", "The overflow policy is unknown.");
    }
    if (data_.thresholds.empty() || data_.thresholds.size() > max_progression_thresholds) {
        return reject("invalid_progression_thresholds", "The threshold count is invalid.");
    }
    std::int64_t previous = 0;
    for (const auto threshold : data_.thresholds) {
        if (threshold <= previous) {
            return reject("invalid_progression_thresholds",
                          "Thresholds must be positive and strictly ascending.");
        }
        previous = threshold;
    }
    for (const auto& [name, amount] : data_.awards) {
        if (blank(name) || amount <= 0) {
            return reject("invalid_progression_award", "Awards need a name and a positive amount.");
        }
    }
    std::set<std::string> ids;
    for (const auto& reward : data_.rewards) {
        if (reward.level < 2 || reward.level > max_level() || !valid_reward(reward) ||
            !ids.insert(reward.id).second) {
            return reject("invalid_progression_reward", "A level reward is invalid.");
        }
    }
    return Result<void>::success();
}

Result<std::shared_ptr<const ProgressionDefinition>> find_progression_definition(
    const AssetRegistry& registry, const AssetId& id) {
    using Found = Result<std::shared_ptr<const ProgressionDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto progression = std::dynamic_pointer_cast<const ProgressionDefinition>(asset.value());
    if (!progression) {
        return Found::failure({ErrorCategory::invalid_argument, "not_a_progression",
                               "The asset is not a progression definition."});
    }
    return Found::success(std::move(progression));
}

Result<void> check_progression_references(const ProgressionData& data,
                                          const AssetRegistry& registry) {
    for (const auto& reward : data.rewards) {
        AssetKind kind = AssetKind::unknown;
        if (reward.type == "item") kind = AssetKind::item_definition;
        if (reward.type == "currency") kind = AssetKind::currency_definition;
        if (reward.type == "reputation") kind = AssetKind::reputation_definition;
        if (reward.type == "spell_timed" || reward.type == "spell_charges") {
            kind = AssetKind::spell_definition;
        }
        if (kind == AssetKind::unknown) continue;
        const auto asset = registry.find(reward.target);
        if (!asset || asset.value()->kind() != kind) {
            return reject("invalid_reference",
                          "A reward target is missing or of another kind.");
        }
    }
    return Result<void>::success();
}

ValidationResult ProgressionDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* progression = dynamic_cast<const ProgressionDefinition*>(&asset);
    if (progression == nullptr || !progression->metadata().validate()) return result;
    if (const auto valid = progression->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.progression." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = progression->id();
        message.object_type = "ProgressionDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult ProgressionReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        const auto* progression = dynamic_cast<const ProgressionDefinition*>(asset.get());
        if (progression == nullptr || !progression->validate()) continue;
        if (const auto found = check_progression_references(progression->data(), registry);
            !found) {
            ValidationMessage message;
            message.code = "asset.progression." + found.error().code;
            message.message = found.error().message;
            message.asset_id = progression->id();
            message.object_type = "ProgressionDefinition";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonProgressionDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::progression_definition;
}

Result<std::string> JsonProgressionDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* progression = dynamic_cast<const ProgressionDefinition*>(&definition);
    if (progression == nullptr) {
        return Result<std::string>::failure(
            unreadable("The asset is not a progression definition."));
    }
    if (const auto valid = progression->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::progression_definition}.serialize(definition);
    if (!envelope) return envelope;

    const auto& data = progression->data();
    Json rewards = Json::array();
    for (const auto& reward : data.rewards) {
        Json entry = {{"id", reward.id},
                      {"level", reward.level},
                      {"type", reward.type},
                      {"amount", reward.amount}};
        if (!reward.target.is_null()) entry["target"] = reward.target.to_string();
        if (!reward.key.empty()) entry["key"] = reward.key;
        rewards.push_back(std::move(entry));
    }
    Json awards = Json::object();
    for (const auto& [name, amount] : data.awards) awards[name] = amount;
    Json document = Json::parse(envelope.value());
    document["asset"]["progression"] = {
        {"thresholds", data.thresholds},
        {"overflow", data.overflow == ProgressionOverflow::keep ? "keep" : "discard"},
        {"awards", std::move(awards)},
        {"rewards", std::move(rewards)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Progression text is not valid UTF-8."));
    }
}

Result<Definition> JsonProgressionDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::progression_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    ProgressionData data;
    if (!asset.contains("progression") || !read_data(asset["progression"], data)) {
        return Result<Definition>::failure(
            unreadable("A progression field is missing or invalid."));
    }
    auto progression =
        std::make_shared<ProgressionDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = progression->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(progression));
}

} // namespace retroforge::core
