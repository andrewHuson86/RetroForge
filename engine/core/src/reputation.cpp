#include <retroforge/engine/reputation.hpp>

#include <algorithm>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;
using Json = nlohmann::ordered_json;

core::Error error(const char* code, const char* message,
                  core::ErrorCategory category = core::ErrorCategory::invalid_argument) {
    return {category, code, message};
}

Done unreadable() {
    return Done::failure(error("reputation.invalid_document", "The reputation document is invalid.",
                               core::ErrorCategory::serialization));
}

bool read_id(const Json& object, const char* key, core::AssetId& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    const auto id = core::AssetId::parse(it->get<std::string>());
    if (!id || id.value().is_null()) return false;
    output = id.value();
    return true;
}

} // namespace

core::Result<ReputationStore::Current> ReputationStore::current(
    const core::AssetId& actor_id, const core::AssetId& target_id) const {
    using Found = core::Result<Current>;
    if (actor_id.is_null()) {
        return Found::failure(error("reputation.actor", "The actor ID must not be null."));
    }
    const auto definition = core::find_reputation_definition(registry_, target_id);
    if (!definition) return Found::failure(definition.error());
    if (const auto valid = definition.value()->validate(); !valid) {
        return Found::failure(valid.error());
    }
    const auto stored = values_.find({actor_id, target_id});
    const std::int64_t value = stored == values_.end() ? definition.value()->data().default_value
                                                       : stored->second;
    return Found::success({definition.value(), value});
}

core::Result<std::int64_t> ReputationStore::value(const core::AssetId& actor_id,
                                                  const core::AssetId& target_id) const {
    using Found = core::Result<std::int64_t>;
    const auto found = current(actor_id, target_id);
    return found ? Found::success(found.value().value) : Found::failure(found.error());
}

core::Result<std::string> ReputationStore::level(const core::AssetId& actor_id,
                                                 const core::AssetId& target_id) const {
    using Found = core::Result<std::string>;
    const auto found = current(actor_id, target_id);
    if (!found) return Found::failure(found.error());
    const auto* level = found.value().definition->level_at(found.value().value);
    if (!level) {
        return Found::failure(error("reputation.bounds", "The value is out of bounds."));
    }
    return Found::success(level->id);
}

core::Result<bool> ReputationStore::meets(const core::AssetId& actor_id,
                                          const ReputationRequirement& requirement) const {
    using Met = core::Result<bool>;
    const auto found = current(actor_id, requirement.target_id);
    if (!found) return Met::failure(found.error());
    const auto& [definition, value] = found.value();
    const auto& [target, minimum, maximum, level] = requirement;
    if ((!minimum && !maximum && !level) || (minimum && maximum && *minimum > *maximum) ||
        (level && !definition->level(*level))) {
        return Met::failure(
            error("reputation.requirement", "The reputation requirement is invalid."));
    }
    const auto* reached = definition->level_at(value);
    return Met::success((!minimum || value >= *minimum) && (!maximum || value <= *maximum) &&
                        (!level || (reached && reached->id == *level)));
}

core::Result<void> ReputationStore::set(const core::AssetId& actor_id,
                                        const core::AssetId& target_id, std::int64_t value) {
    const auto found = current(actor_id, target_id);
    if (!found) return Done::failure(found.error());
    const auto& data = found.value().definition->data();
    const auto before = found.value().value;
    const auto after = std::clamp(value, data.minimum, data.maximum);
    if (after == before) return Done::success();
    const Key key{actor_id, target_id};
    values_[key] = after;
    announce(key, *found.value().definition, before, after);
    return Done::success();
}

core::Result<void> ReputationStore::increase(const core::AssetId& actor_id,
                                             const core::AssetId& target_id,
                                             std::uint64_t amount) {
    const auto found = current(actor_id, target_id);
    if (!found) return Done::failure(found.error());
    const auto most = found.value().definition->data().maximum;
    const auto value = found.value().value;
    // Unsigned arithmetic gives the exact distance without signed overflow.
    const auto room = static_cast<std::uint64_t>(most) - static_cast<std::uint64_t>(value);
    return set(actor_id, target_id,
               amount >= room ? most
                              : static_cast<std::int64_t>(static_cast<std::uint64_t>(value) +
                                                          amount));
}

core::Result<void> ReputationStore::decrease(const core::AssetId& actor_id,
                                             const core::AssetId& target_id,
                                             std::uint64_t amount) {
    const auto found = current(actor_id, target_id);
    if (!found) return Done::failure(found.error());
    const auto least = found.value().definition->data().minimum;
    const auto value = found.value().value;
    const auto room = static_cast<std::uint64_t>(value) - static_cast<std::uint64_t>(least);
    return set(actor_id, target_id,
               amount >= room ? least
                              : static_cast<std::int64_t>(static_cast<std::uint64_t>(value) -
                                                          amount));
}

core::Result<void> ReputationStore::reset(const core::AssetId& actor_id,
                                          const core::AssetId& target_id) {
    const auto found = current(actor_id, target_id);
    if (!found) return Done::failure(found.error());
    const auto before = found.value().value;
    const auto after = found.value().definition->data().default_value;
    const Key key{actor_id, target_id};
    values_.erase(key);
    if (after != before) announce(key, *found.value().definition, before, after);
    return Done::success();
}

void ReputationStore::announce(const Key& key, const core::ReputationDefinition& definition,
                               std::int64_t before, std::int64_t after) {
    if (!sink_) return;
    const auto* from = definition.level_at(before);
    const auto* to = definition.level_at(after);
    const ReputationChange change{key.first, key.second, before, after,
                                  from ? from->id : "", to ? to->id : ""};
    pending_.push_back(ReputationValueChanged{change});
    if (change.before_level != change.after_level) {
        pending_.push_back(ReputationLevelChanged{change});
    }
    const bool rising = after > before;
    const auto& levels = definition.data().levels;
    for (std::size_t step = 1; step < levels.size(); ++step) {
        const auto& level = levels[rising ? step : levels.size() - step];
        if ((before >= level.minimum) != (after >= level.minimum)) {
            pending_.push_back(
                ReputationThresholdCrossed{change, level.minimum, level.id, rising});
        }
    }
    if (publishing_) return; // The outer call delivers them.
    publishing_ = true;
    while (!pending_.empty()) {
        const DomainNotification next = std::move(pending_.front());
        pending_.pop_front();
        if (sink_) sink_->publish(next);
    }
    publishing_ = false;
}

core::Result<std::string> ReputationStore::serialize() const {
    Json values = Json::array();
    for (const auto& [key, value] : values_) {
        values.push_back({{"actor_id", key.first.to_string()},
                          {"target_id", key.second.to_string()},
                          {"value", value}});
    }
    const Json document = {{"format_version", 1}, {"reputation", {{"values", values}}}};
    return core::Result<std::string>::success(document.dump(2));
}

core::Result<void> ReputationStore::load(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("reputation")) {
        return unreadable();
    }
    const Json& reputation = document["reputation"];
    if (!reputation.is_object() || !reputation.contains("values") ||
        !reputation["values"].is_array()) {
        return unreadable();
    }
    Values values;
    for (const auto& entry : reputation["values"]) {
        core::AssetId actor;
        core::AssetId target;
        if (!entry.is_object() || !read_id(entry, "actor_id", actor) ||
            !read_id(entry, "target_id", target) || !entry.contains("value") ||
            !entry["value"].is_number_integer()) {
            return unreadable();
        }
        const Json& number = entry["value"];
        if (number.is_number_unsigned() &&
            number.get<std::uint64_t>() >
                static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            return unreadable();
        }
        const auto value = number.get<std::int64_t>();
        const auto definition = core::find_reputation_definition(registry_, target);
        if (!definition) return Done::failure(definition.error());
        if (const auto valid = definition.value()->validate(); !valid) return valid;
        if (value < definition.value()->data().minimum ||
            value > definition.value()->data().maximum ||
            !values.emplace(Key{actor, target}, value).second) {
            return unreadable();
        }
    }
    values_.swap(values);
    return Done::success();
}

} // namespace retroforge::engine
