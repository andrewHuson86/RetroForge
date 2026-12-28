#include <retroforge/engine/progression.hpp>

#include "event_internal.hpp"

#include <algorithm>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using core::AssetId;
using Done = core::Result<void>;
using Json = nlohmann::ordered_json;
using detail::event_error;
using detail::event_reject;

constexpr auto most = std::numeric_limits<std::int64_t>::max();
using Granted = core::Result<RewardChange>;

std::int64_t whole(std::uint64_t value) {
    return static_cast<std::int64_t>(std::min(value, static_cast<std::uint64_t>(most)));
}

// The change that applying made to what read returns.
template <typename Read> Granted measured(const Read& read, const Done& applied, std::int64_t before) {
    return applied ? Granted::success({before, read()}) : Granted::failure(applied.error());
}

Done unreadable() {
    return Done::failure({core::ErrorCategory::serialization, "progression.invalid_document",
                          "The progression document is invalid."});
}

core::Result<std::shared_ptr<const core::ProgressionDefinition>> usable(
    const core::AssetRegistry& registry, const AssetId& id) {
    using Found = core::Result<std::shared_ptr<const core::ProgressionDefinition>>;
    auto found = core::find_progression_definition(registry, id);
    if (!found) return found;
    auto valid = found.value()->validate();
    if (valid) valid = core::check_progression_references(found.value()->data(), registry);
    return valid ? found : Found::failure(valid.error());
}

bool read_id(const Json& value, AssetId& output) {
    if (!value.is_string()) return false;
    const auto id = AssetId::parse(value.get<std::string>());
    if (!id || id.value().is_null()) return false;
    output = id.value();
    return true;
}

bool read_count(const Json& object, const char* key, std::int64_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_integer()) return false;
    if (it->is_number_unsigned() &&
        it->get<std::uint64_t>() > static_cast<std::uint64_t>(most)) {
        return false;
    }
    output = it->get<std::int64_t>();
    return output >= 0;
}

} // namespace

void ProgressionStore::set_reward_handler(const std::string& type, LevelRewardHandler handler) {
    if (handler) {
        handlers_[type] = std::move(handler);
    } else {
        handlers_.erase(type);
    }
}

Done ProgressionStore::add(const AssetId& character, const AssetId& definition_id) {
    if (character.is_null()) {
        return event_reject("progression.character", "The character ID must not be null.");
    }
    if (states_.contains(character)) {
        return event_reject("progression.exists", "The character already has progression.");
    }
    const auto definition = usable(registry_, definition_id);
    if (!definition) return Done::failure(definition.error());
    states_[character].definition_id = definition_id;
    return Done::success();
}

const ProgressionState* ProgressionStore::find(const AssetId& character) const noexcept {
    const auto found = states_.find(character);
    return found == states_.end() ? nullptr : &found->second;
}

core::Result<std::uint32_t> ProgressionStore::level(const AssetId& character) const {
    using Found = core::Result<std::uint32_t>;
    const auto* state = find(character);
    if (!state) {
        return Found::failure(
            event_error("progression.unknown", "The character has no progression."));
    }
    const auto definition = usable(registry_, state->definition_id);
    return definition ? Found::success(definition.value()->level_at(state->experience))
                      : Found::failure(definition.error());
}

Done ProgressionStore::award(const AssetId& character, std::int64_t amount,
                             const std::string& source, const AssetId& delivery) {
    const auto found = states_.find(character);
    if (found == states_.end()) {
        return event_reject("progression.unknown", "The character has no progression.");
    }
    if (amount <= 0) {
        return event_reject("progression.amount", "An award must be positive.");
    }
    auto& state = found->second;
    const auto definition = usable(registry_, state.definition_id);
    if (!definition) return Done::failure(definition.error());
    if (!delivery.is_null() && !state.deliveries.insert(delivery).second) return Done::success();

    const auto& data = definition.value()->data();
    const auto limit =
        data.overflow == core::ProgressionOverflow::keep ? most : data.thresholds.back();
    const auto before = state.experience;
    // Saved experience can be above a threshold that the project later lowered.
    const auto room = std::max<std::int64_t>(limit - before, 0);
    state.experience = before + std::min(amount, room);
    if (state.experience == before) return Done::success();

    const auto from = definition.value()->level_at(before);
    const auto to = definition.value()->level_at(state.experience);
    const ProgressionRef ref{character, state.definition_id};
    pending_.push_back(ExperienceGained{ref, before, state.experience, source});
    if (to != from) pending_.push_back(LevelChanged{ref, from, to});
    // A failed reward does not undo the award; claim_rewards retries it.
    if (to != from) static_cast<void>(grant(character, from));
    flush();
    return Done::success();
}

Done ProgressionStore::award_rule(const AssetId& character, const std::string& rule,
                                  const AssetId& delivery) {
    const auto* state = find(character);
    if (!state) {
        return event_reject("progression.unknown", "The character has no progression.");
    }
    const auto definition = usable(registry_, state->definition_id);
    if (!definition) return Done::failure(definition.error());
    const auto& awards = definition.value()->data().awards;
    const auto amount = awards.find(rule);
    if (amount == awards.end()) {
        return event_reject("progression.rule", "There is no such award rule.");
    }
    return award(character, amount->second, rule, delivery);
}

Done ProgressionStore::spend_skill_points(const AssetId& character, std::int64_t amount) {
    const auto found = states_.find(character);
    if (found == states_.end()) {
        return event_reject("progression.unknown", "The character has no progression.");
    }
    if (amount <= 0 || amount > found->second.skill_points) {
        return event_reject("progression.points", "The skill points cannot be spent.");
    }
    found->second.skill_points -= amount;
    return Done::success();
}

Done ProgressionStore::claim_rewards(const AssetId& character) {
    if (!find(character)) {
        return event_reject("progression.unknown", "The character has no progression.");
    }
    const auto result = grant(character, 1);
    flush();
    return result;
}

Done ProgressionStore::grant(const AssetId& character, std::uint32_t above) {
    // The state stays in place: load is refused while granting.
    auto& state = states_.at(character);
    const auto definition = usable(registry_, state.definition_id);
    if (!definition) return Done::failure(definition.error());
    const auto reached = definition.value()->level_at(state.experience);
    auto rewards = definition.value()->data().rewards;
    std::stable_sort(rewards.begin(), rewards.end(),
                     [](const auto& a, const auto& b) { return a.level < b.level; });

    Done first = Done::success();
    ++granting_;
    for (const auto& reward : rewards) {
        if (reward.level <= above || reward.level > reached) continue;
        // Claimed first, so a handler that calls back cannot grant it twice.
        if (!state.claimed_rewards.insert(reward.id).second) continue;
        Granted result = Granted::success({});
        if (reward.type == "skill_points") {
            if (reward.amount > most - state.skill_points) {
                result = Granted::failure(
                    event_error("progression.overflow", "Skill points would overflow."));
            } else {
                result.value() = {state.skill_points, state.skill_points + reward.amount};
                state.skill_points += reward.amount;
            }
        } else if (const auto handler = handlers_.find(reward.type); handler != handlers_.end()) {
            const auto grant_reward = handler->second; // It may replace itself.
            result = grant_reward(character, reward);
        } else {
            result = Granted::failure(
                event_error("progression.no_handler", "The reward type has no handler."));
        }
        if (!result) {
            state.claimed_rewards.erase(reward.id);
            if (first) first = Done::failure(result.error());
            continue;
        }
        pending_.push_back(ProgressionRewardGranted{
            {character, state.definition_id}, reward, result.value()});
    }
    --granting_;
    return first;
}

void ProgressionStore::flush() {
    if (granting_ > 0 || flushing_) return; // The outer call delivers them.
    flushing_ = true;
    while (!pending_.empty()) {
        const DomainNotification next = std::move(pending_.front());
        pending_.pop_front();
        if (sink_) sink_->publish(next);
    }
    flushing_ = false;
}

core::Result<std::string> ProgressionStore::serialize() const {
    Json characters = Json::array();
    for (const auto& [id, state] : states_) {
        Json deliveries = Json::array();
        for (const auto& delivery : state.deliveries) deliveries.push_back(delivery.to_string());
        characters.push_back({{"character_id", id.to_string()},
                              {"definition_id", state.definition_id.to_string()},
                              {"experience", state.experience},
                              {"skill_points", state.skill_points},
                              {"claimed_rewards", state.claimed_rewards},
                              {"deliveries", std::move(deliveries)}});
    }
    const Json document = {{"format_version", 1},
                           {"progression", {{"characters", std::move(characters)}}}};
    try {
        return core::Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        return core::Result<std::string>::failure(unreadable().error());
    }
}

Done ProgressionStore::load(std::string_view serialized) {
    if (granting_ > 0) {
        return event_reject("progression.busy", "Cannot load while granting rewards.");
    }
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("progression")) {
        return unreadable();
    }
    const Json& progression = document["progression"];
    if (!progression.is_object() || !progression.contains("characters") ||
        !progression["characters"].is_array()) {
        return unreadable();
    }
    States states;
    for (const auto& entry : progression["characters"]) {
        AssetId id;
        ProgressionState state;
        if (!entry.is_object() || !entry.contains("character_id") ||
            !read_id(entry["character_id"], id) || !entry.contains("definition_id") ||
            !read_id(entry["definition_id"], state.definition_id) ||
            !read_count(entry, "experience", state.experience) ||
            !read_count(entry, "skill_points", state.skill_points) ||
            !entry.contains("claimed_rewards") || !entry["claimed_rewards"].is_array() ||
            !entry.contains("deliveries") || !entry["deliveries"].is_array()) {
            return unreadable();
        }
        for (const auto& reward : entry["claimed_rewards"]) {
            if (!reward.is_string() ||
                !state.claimed_rewards.insert(reward.get<std::string>()).second) {
                return unreadable();
            }
        }
        for (const auto& value : entry["deliveries"]) {
            AssetId delivery;
            if (!read_id(value, delivery) || !state.deliveries.insert(delivery).second) {
                return unreadable();
            }
        }
        const auto definition = usable(registry_, state.definition_id);
        if (!definition) return Done::failure(definition.error());
        if (!states.emplace(id, std::move(state)).second) return unreadable();
    }
    states_.swap(states);
    return Done::success();
}

void set_standard_level_reward_handlers(
    ProgressionStore& progression,
    std::function<QuestRewardTarget(const AssetId& character)> targets,
    ReputationStore& reputation) {
    const auto missing = [] {
        return Granted::failure(
            event_error("progression.reward_target", "The character cannot receive this."));
    };
    progression.set_reward_handler("item", [targets, missing](const auto& id, const auto& reward) {
        Character* character = targets ? targets(id).character : nullptr;
        if (!character) return missing();
        const auto held = [&] { return whole(character->inventory().count(reward.target)); };
        const auto before = held();
        return measured(held,
                        character->inventory().add(reward.target,
                                                   static_cast<std::uint32_t>(reward.amount)),
                        before);
    });
    progression.set_reward_handler(
        "currency", [targets, missing](const auto& id, const auto& reward) {
            Wallet* wallet = targets ? targets(id).wallet : nullptr;
            if (!wallet) return missing();
            const auto balance = [&] { return whole(wallet->balance(reward.target)); };
            const auto before = balance();
            return measured(
                balance, wallet->add(reward.target, static_cast<std::uint64_t>(reward.amount)),
                before);
        });
    progression.set_reward_handler(
        "statistic", [targets, missing](const auto& id, const auto& reward) {
            Character* character = targets ? targets(id).character : nullptr;
            if (!character) return missing();
            using Limits = std::numeric_limits<std::int64_t>;
            const auto& base = character->base_statistics();
            const auto found = base.find(reward.key);
            const std::int64_t value = found == base.end() ? 0 : found->second;
            if ((reward.amount > 0 && value > Limits::max() - reward.amount) ||
                (reward.amount < 0 && value < Limits::min() - reward.amount)) {
                return Granted::failure(
                    event_error("progression.overflow", "The statistic would overflow."));
            }
            const auto set = character->set_statistic(reward.key, value + reward.amount);
            return set ? Granted::success({value, value + reward.amount})
                       : Granted::failure(set.error());
        });
    progression.set_reward_handler("reputation", [&reputation](const auto& id,
                                                               const auto& reward) {
        const auto before = reputation.value(id, reward.target);
        if (!before) return Granted::failure(before.error());
        // Negated as unsigned, so the lowest value does not overflow.
        const auto applied =
            reward.amount > 0
                ? reputation.increase(id, reward.target,
                                      static_cast<std::uint64_t>(reward.amount))
                : reputation.decrease(id, reward.target,
                                      0U - static_cast<std::uint64_t>(reward.amount));
        return measured([&] { return reputation.value(id, reward.target).value(); }, applied,
                        before.value());
    });
}

void set_experience_reward_handler(QuestLog& log, ProgressionStore& progression) {
    // The log already grants each quest reward only once.
    log.set_reward_handler("experience", [&progression](const auto& owner, const auto& reward) {
        return progression.award(owner, reward.amount, "quest");
    });
}

void set_progression_action_handlers(EventInterpreter& events, ProgressionStore& progression) {
    // An action that already has a handler keeps it.
    static_cast<void>(events.set_handler(
        "experience.award", [&progression](const ActionCall& call) {
            const bool amount = call.parameters.contains("amount");
            if (amount == call.parameters.contains("rule")) return detail::bad_parameter();
            AssetId delivery;
            if (call.parameters.contains("delivery")) {
                delivery = detail::argument<AssetId>(call, "delivery");
            }
            return detail::no_value(
                amount ? progression.award(call.actor,
                                           detail::argument<std::int64_t>(call, "amount"),
                                           "event", delivery)
                       : progression.award_rule(
                             call.actor, detail::argument<std::string>(call, "rule"), delivery));
        }));
}

} // namespace retroforge::engine
