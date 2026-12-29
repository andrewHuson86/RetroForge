#include <retroforge/core/quest_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <limits>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "requirement_json.hpp"

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

constexpr const char* status_names[] = {"available", "active", "completed", "failed", "abandoned"};
constexpr const char* requirement_names[] = {"quest_status", "item", "statistic", "reputation",
                                             "world"};
constexpr const char* objective_names[] = {"item_collection", "entity_defeat", "interaction",
                                           "dialogue",        "location",      "container",
                                           "quest_state",     "reputation"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_quest", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

template <typename Enum, std::size_t Size>
bool known(Enum value, const char* const (&)[Size]) {
    return static_cast<std::size_t>(value) < Size;
}

bool ordered(const std::optional<std::int64_t>& low, const std::optional<std::int64_t>& high) {
    return !low || !high || *low <= *high;
}

using detail::read_requirement;
using detail::valid_requirement;
using detail::write_requirements;

bool valid_objective(const QuestObjective& objective) {
    if (blank(objective.id) || !known(objective.type, objective_names) ||
        !known(objective.status, status_names) || objective.count == 0 ||
        !ordered(objective.minimum, objective.maximum)) {
        return false;
    }
    switch (objective.type) {
    case QuestObjectiveType::item_collection: return !objective.target.is_null();
    case QuestObjectiveType::quest_state:
        return !objective.target.is_null() && objective.count == 1;
    case QuestObjectiveType::reputation:
        return !objective.target.is_null() && objective.count == 1 &&
               (objective.minimum || objective.maximum || objective.level);
    default: return !objective.target.is_null() || !blank(objective.key);
    }
}

bool valid_reward(const QuestReward& reward) {
    if (blank(reward.id) || blank(reward.type)) return false;
    if (reward.type == "item") {
        return !reward.target.is_null() && reward.amount > 0 &&
               reward.amount <= std::numeric_limits<std::uint32_t>::max();
    }
    if (reward.type == "currency") return !reward.target.is_null() && reward.amount > 0;
    if (reward.type == "spell_timed" || reward.type == "spell_charges") {
        return !reward.target.is_null() && reward.amount > 0 &&
               reward.amount <= std::numeric_limits<std::uint32_t>::max();
    }
    if (reward.type == "statistic") return !blank(reward.key) && reward.amount != 0;
    if (reward.type == "reputation") return !reward.target.is_null() && reward.amount != 0;
    return true;
}

// Writing. Members with their default value are omitted.
void put_common(Json& object, const AssetId& target, const std::string& key,
                const std::optional<std::int64_t>& minimum,
                const std::optional<std::int64_t>& maximum,
                const std::optional<std::string>& level, QuestStatus status) {
    if (!target.is_null()) object["target"] = target.to_string();
    if (!key.empty()) object["key"] = key;
    if (minimum) object["minimum"] = *minimum;
    if (maximum) object["maximum"] = *maximum;
    if (level) object["level"] = *level;
    object["status"] = status_names[static_cast<std::size_t>(status)];
}

Json write_data(const QuestData& data) {
    Json steps = Json::array();
    for (const auto& step : data.steps) {
        Json objectives = Json::array();
        for (const auto& objective : step.objectives) {
            Json object = {{"id", objective.id},
                           {"description", objective.description},
                           {"type", objective_names[static_cast<std::size_t>(objective.type)]},
                           {"count", objective.count}};
            put_common(object, objective.target, objective.key, objective.minimum,
                       objective.maximum, objective.level, objective.status);
            objectives.push_back(std::move(object));
        }
        Json branches = Json::array();
        for (const auto& branch : step.branches) {
            branches.push_back({{"step", branch.step},
                                {"requirements", write_requirements(branch.requirements)},
                                {"choice", branch.choice}});
        }
        steps.push_back({{"id", step.id},
                         {"description", step.description},
                         {"sequential", step.sequential},
                         {"objectives", std::move(objectives)},
                         {"branches", std::move(branches)},
                         {"final", step.final}});
    }
    Json rewards = Json::array();
    for (const auto& reward : data.rewards) {
        Json object = {{"id", reward.id}, {"type", reward.type}, {"amount", reward.amount}};
        if (!reward.target.is_null()) object["target"] = reward.target.to_string();
        if (!reward.key.empty()) object["key"] = reward.key;
        rewards.push_back(std::move(object));
    }
    return {{"name", data.name},
            {"description", data.description},
            {"category", data.category},
            {"repeatable", data.repeatable},
            {"requirements", write_requirements(data.requirements)},
            {"steps", std::move(steps)},
            {"rewards", std::move(rewards)}};
}

// Reading. An absent member keeps the default; a wrong type fails.
bool read(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

bool read(const Json& object, const char* key, bool& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_boolean()) return false;
    output = it->get<bool>();
    return true;
}

bool fits_signed(const Json& value) {
    return value.is_number_integer() &&
           (!value.is_number_unsigned() ||
            value.get<std::uint64_t>() <=
                static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
}

bool read(const Json& object, const char* key, std::int64_t& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!fits_signed(*it)) return false;
    output = it->get<std::int64_t>();
    return true;
}

bool read(const Json& object, const char* key, std::uint64_t& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_number_unsigned()) return false;
    output = it->get<std::uint64_t>();
    return true;
}

template <typename Value>
bool read(const Json& object, const char* key, std::optional<Value>& output) {
    if (!object.contains(key)) return true;
    Value value{};
    if (!read(object, key, value)) return false;
    output = std::move(value);
    return true;
}

bool read(const Json& object, const char* key, AssetId& output) {
    std::string text;
    if (!object.contains(key)) return true;
    if (!read(object, key, text)) return false;
    const auto id = AssetId::parse(text);
    if (!id) return false;
    output = id.value();
    return true;
}

template <typename Enum, std::size_t Size>
bool read_name(const Json& object, const char* key, const char* const (&names)[Size],
               Enum& output) {
    std::string text;
    if (!object.contains(key)) return true;
    if (!read(object, key, text)) return false;
    for (std::size_t index = 0; index < Size; ++index) {
        if (text == names[index]) {
            output = static_cast<Enum>(index);
            return true;
        }
    }
    return false;
}

template <typename Item, typename Reader>
bool read_array(const Json& object, const char* key, std::vector<Item>& output, Reader reader) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_array()) return false;
    for (const auto& entry : *it) {
        Item item;
        if (!entry.is_object() || !reader(entry, item)) return false;
        output.push_back(std::move(item));
    }
    return true;
}

template <typename Target>
bool read_common(const Json& object, Target& output) {
    return read(object, "target", output.target) && read(object, "key", output.key) &&
           read(object, "minimum", output.minimum) && read(object, "maximum", output.maximum) &&
           read(object, "level", output.level) &&
           read_name(object, "status", status_names, output.status);
}

bool read_objective(const Json& object, QuestObjective& objective) {
    return read(object, "id", objective.id) &&
           read(object, "description", objective.description) && object.contains("type") &&
           read_name(object, "type", objective_names, objective.type) &&
           read(object, "count", objective.count) && read_common(object, objective);
}

bool read_branch(const Json& object, QuestBranch& branch) {
    return read(object, "step", branch.step) && read(object, "choice", branch.choice) &&
           read_array(object, "requirements", branch.requirements, read_requirement);
}

bool read_step(const Json& object, QuestStep& step) {
    return read(object, "id", step.id) && read(object, "description", step.description) &&
           read(object, "sequential", step.sequential) && read(object, "final", step.final) &&
           read_array(object, "objectives", step.objectives, read_objective) &&
           read_array(object, "branches", step.branches, read_branch);
}

bool read_reward(const Json& object, QuestReward& reward) {
    return read(object, "id", reward.id) && read(object, "type", reward.type) &&
           read(object, "target", reward.target) && read(object, "key", reward.key) &&
           read(object, "amount", reward.amount);
}

bool read_data(const Json& object, QuestData& data) {
    return object.is_object() && read(object, "name", data.name) &&
           read(object, "description", data.description) &&
           read(object, "category", data.category) &&
           read(object, "repeatable", data.repeatable) &&
           read_array(object, "requirements", data.requirements, read_requirement) &&
           read_array(object, "steps", data.steps, read_step) &&
           read_array(object, "rewards", data.rewards, read_reward);
}

} // namespace

namespace detail {

bool valid_requirement(const QuestRequirement& need) {
    if (!known(need.type, requirement_names) || !known(need.status, status_names) ||
        !ordered(need.minimum, need.maximum)) {
        return false;
    }
    switch (need.type) {
    case QuestRequirementType::quest_status: return !need.target.is_null();
    case QuestRequirementType::item:
        return !need.target.is_null() && need.minimum && *need.minimum > 0;
    case QuestRequirementType::statistic:
        return !blank(need.key) && (need.minimum || need.maximum);
    case QuestRequirementType::reputation:
        return !need.target.is_null() && (need.minimum || need.maximum || need.level);
    case QuestRequirementType::world: return !blank(need.key);
    }
    return false;
}

Json write_requirements(const std::vector<QuestRequirement>& requirements) {
    Json array = Json::array();
    for (const auto& need : requirements) {
        Json object = {{"type", requirement_names[static_cast<std::size_t>(need.type)]}};
        put_common(object, need.target, need.key, need.minimum, need.maximum, need.level,
                   need.status);
        array.push_back(std::move(object));
    }
    return array;
}

bool read_requirement(const Json& object, QuestRequirement& need) {
    return object.contains("type") && read_name(object, "type", requirement_names, need.type) &&
           read_common(object, need);
}

} // namespace detail

Result<void> validate_quest_data(const QuestData& data) {
    for (const auto& need : data.requirements) {
        if (!valid_requirement(need)) {
            return reject("invalid_quest_requirement", "A quest requirement is invalid.");
        }
    }
    if (data.steps.empty()) return reject("invalid_quest_step", "A quest needs a step.");
    std::map<std::string, std::size_t> steps;
    std::set<std::string> objectives;
    for (std::size_t index = 0; index < data.steps.size(); ++index) {
        const auto& step = data.steps[index];
        if (blank(step.id) || step.objectives.empty() || !steps.emplace(step.id, index).second) {
            return reject("invalid_quest_step", "Steps need unique IDs and an objective.");
        }
        for (const auto& objective : step.objectives) {
            if (!valid_objective(objective) || !objectives.insert(objective.id).second) {
                return reject("invalid_quest_objective", "A quest objective is invalid.");
            }
        }
    }
    for (std::size_t index = 0; index < data.steps.size(); ++index) {
        for (const auto& branch : data.steps[index].branches) {
            const auto target = steps.find(branch.step);
            // Forward only, so a quest can never loop.
            if (data.steps[index].final || target == steps.end() || target->second <= index) {
                return reject("invalid_quest_branch", "A branch must lead to a later step.");
            }
            for (const auto& need : branch.requirements) {
                if (!valid_requirement(need)) {
                    return reject("invalid_quest_requirement", "A quest requirement is invalid.");
                }
            }
        }
    }
    std::set<std::string> rewards;
    for (const auto& reward : data.rewards) {
        if (!valid_reward(reward) || !rewards.insert(reward.id).second) {
            return reject("invalid_quest_reward", "A quest reward is invalid.");
        }
    }
    return Result<void>::success();
}

Result<std::string> serialize_quest_data(const QuestData& data) {
    try {
        return Result<std::string>::success(write_data(data).dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Quest text is not valid UTF-8."));
    }
}

Result<QuestData> parse_quest_data(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    QuestData data;
    if (!read_data(document, data)) {
        return Result<QuestData>::failure(unreadable("A quest field is invalid."));
    }
    return Result<QuestData>::success(std::move(data));
}

Result<void> QuestDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::quest_definition) {
        return reject("invalid_asset_kind",
                      "A quest definition must have the quest_definition kind.");
    }
    return validate_quest_data(data_);
}

Result<std::shared_ptr<const QuestDefinition>> find_quest_definition(const AssetRegistry& registry,
                                                                     const AssetId& id) {
    using Found = Result<std::shared_ptr<const QuestDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto quest = std::dynamic_pointer_cast<const QuestDefinition>(asset.value());
    if (!quest) {
        return Found::failure({ErrorCategory::invalid_argument, "not_a_quest",
                               "The asset is not a quest definition."});
    }
    return Found::success(std::move(quest));
}

ValidationResult QuestDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* quest = dynamic_cast<const QuestDefinition*>(&asset);
    if (quest == nullptr || !quest->metadata().validate()) return result;
    if (const auto valid = quest->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.quest." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = quest->id();
        message.object_type = "QuestDefinition";
        result.add(std::move(message));
    }
    return result;
}

AssetKind JsonQuestDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::quest_definition;
}

Result<std::string> JsonQuestDefinitionCodec::serialize(const AssetDefinition& definition) const {
    const auto* quest = dynamic_cast<const QuestDefinition*>(&definition);
    if (quest == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a quest definition."));
    }
    if (const auto valid = quest->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::quest_definition}.serialize(definition);
    if (!envelope) return envelope;
    Json document = Json::parse(envelope.value());
    document["asset"]["quest"] = write_data(quest->data());
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        return Result<std::string>::failure(unreadable("Quest text is not valid UTF-8."));
    }
}

Result<Definition> JsonQuestDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::quest_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("quest");
    QuestData data;
    if (object == asset.end() || !read_data(*object, data)) {
        return Result<Definition>::failure(unreadable("A quest field is missing or invalid."));
    }
    auto quest = std::make_shared<QuestDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = quest->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(quest));
}

} // namespace retroforge::core
