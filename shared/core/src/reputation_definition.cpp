#include <retroforge/core/reputation_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_reputation", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

const char* type_name(ReputationTargetType type) noexcept {
    switch (type) {
    case ReputationTargetType::faction: return "faction";
    case ReputationTargetType::organization: return "organization";
    case ReputationTargetType::individual: return "individual";
    }
    return nullptr;
}

bool read_integer(const Json& object, const char* key, std::int64_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer() ||
        (it->is_number_unsigned() &&
         it->get<std::uint64_t>() >
             static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))) {
        return false;
    }
    output = it->get<std::int64_t>();
    return true;
}

bool read_text(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

bool read_data(const Json& object, ReputationData& data) {
    std::string type;
    const auto levels = object.find("levels");
    if (!read_text(object, "target_type", type) || !read_integer(object, "minimum", data.minimum) ||
        !read_integer(object, "maximum", data.maximum) ||
        !read_integer(object, "default", data.default_value) || levels == object.end() ||
        !levels->is_array()) {
        return false;
    }
    if (type == "faction") {
        data.target_type = ReputationTargetType::faction;
    } else if (type == "organization") {
        data.target_type = ReputationTargetType::organization;
    } else if (type == "individual") {
        data.target_type = ReputationTargetType::individual;
    } else {
        return false;
    }
    for (const auto& entry : *levels) {
        ReputationLevel level;
        if (!entry.is_object() || !read_text(entry, "id", level.id) ||
            !read_text(entry, "name", level.name) ||
            !read_integer(entry, "minimum", level.minimum) ||
            !read_integer(entry, "maximum", level.maximum)) {
            return false;
        }
        data.levels.push_back(std::move(level));
    }
    return true;
}

} // namespace

const ReputationLevel* ReputationDefinition::level(std::string_view id) const noexcept {
    for (const auto& entry : data_.levels) {
        if (entry.id == id) return &entry;
    }
    return nullptr;
}

const ReputationLevel* ReputationDefinition::level_at(std::int64_t value) const noexcept {
    for (const auto& entry : data_.levels) {
        if (value >= entry.minimum && value <= entry.maximum) return &entry;
    }
    return nullptr;
}

Result<void> ReputationDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::reputation_definition) {
        return reject("invalid_asset_kind",
                      "A reputation definition must have the reputation_definition kind.");
    }
    if (type_name(data_.target_type) == nullptr) {
        return reject("invalid_reputation_target", "The target type is unknown.");
    }
    if (data_.minimum > data_.maximum || data_.default_value < data_.minimum ||
        data_.default_value > data_.maximum) {
        return reject("invalid_reputation_bounds",
                      "The default must lie within minimum and maximum.");
    }
    std::set<std::string> ids;
    std::set<std::string> names;
    std::int64_t next = data_.minimum;
    bool complete = false;
    for (const auto& entry : data_.levels) {
        if (blank(entry.id) || blank(entry.name) || !ids.insert(entry.id).second ||
            !names.insert(entry.name).second) {
            return reject("invalid_reputation_level", "Levels need unique IDs and names.");
        }
        if (complete || entry.minimum != next || entry.maximum < entry.minimum ||
            entry.maximum > data_.maximum) {
            return reject("invalid_reputation_range",
                          "Levels must cover the bounds in order without gaps or overlaps.");
        }
        complete = entry.maximum == data_.maximum;
        if (!complete) next = entry.maximum + 1; // Cannot overflow: below maximum.
    }
    if (!complete) {
        return reject("invalid_reputation_range",
                      "Levels must cover the bounds in order without gaps or overlaps.");
    }
    return Result<void>::success();
}

Result<std::shared_ptr<const ReputationDefinition>> find_reputation_definition(
    const AssetRegistry& registry, const AssetId& id) {
    using Found = Result<std::shared_ptr<const ReputationDefinition>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto reputation = std::dynamic_pointer_cast<const ReputationDefinition>(asset.value());
    if (!reputation) {
        return Found::failure({ErrorCategory::invalid_argument, "not_a_reputation",
                               "The asset is not a reputation definition."});
    }
    return Found::success(std::move(reputation));
}

ValidationResult ReputationDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* reputation = dynamic_cast<const ReputationDefinition*>(&asset);
    if (reputation == nullptr || !reputation->metadata().validate()) return result;
    if (const auto valid = reputation->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.reputation." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = reputation->id();
        message.object_type = "ReputationDefinition";
        result.add(std::move(message));
    }
    return result;
}

AssetKind JsonReputationDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::reputation_definition;
}

Result<std::string> JsonReputationDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* reputation = dynamic_cast<const ReputationDefinition*>(&definition);
    if (reputation == nullptr) {
        return Result<std::string>::failure(
            unreadable("The asset is not a reputation definition."));
    }
    if (const auto valid = reputation->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::reputation_definition}.serialize(definition);
    if (!envelope) return envelope;

    const auto& data = reputation->data();
    Json levels = Json::array();
    for (const auto& entry : data.levels) {
        levels.push_back({{"id", entry.id},
                          {"name", entry.name},
                          {"minimum", entry.minimum},
                          {"maximum", entry.maximum}});
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["reputation"] = {{"target_type", type_name(data.target_type)},
                                       {"minimum", data.minimum},
                                       {"maximum", data.maximum},
                                       {"default", data.default_value},
                                       {"levels", std::move(levels)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Reputation text is not valid UTF-8."));
    }
}

Result<Definition> JsonReputationDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::reputation_definition}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find("reputation");
    ReputationData data;
    if (object == asset.end() || !object->is_object() || !read_data(*object, data)) {
        return Result<Definition>::failure(
            unreadable("A reputation field is missing or invalid."));
    }
    auto reputation =
        std::make_shared<ReputationDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = reputation->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(reputation));
}

} // namespace retroforge::core
