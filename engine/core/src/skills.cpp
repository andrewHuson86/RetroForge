#include <retroforge/engine/skills.hpp>

#include "event_internal.hpp"

#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using core::AssetId;
using Done = core::Result<void>;
using Json = nlohmann::ordered_json;
using detail::event_reject;

Done unreadable() {
    return Done::failure({core::ErrorCategory::serialization, "skills.invalid_document",
                          "The skill document is invalid."});
}

core::Result<std::shared_ptr<const core::SkillTreeDefinition>> usable(
    const core::AssetRegistry& registry, const AssetId& id) {
    using Found = core::Result<std::shared_ptr<const core::SkillTreeDefinition>>;
    auto found = core::find_skill_tree_definition(registry, id);
    if (!found) return found;
    auto valid = found.value()->validate();
    if (valid) valid = core::check_skill_tree_references(found.value()->data(), registry);
    return valid ? found : Found::failure(valid.error());
}

bool usable_ability(const core::AssetRegistry& registry, const AssetId& id) {
    const auto found = core::find_ability_definition(registry, id);
    return found && found.value()->validate();
}

bool read_id(const Json& value, AssetId& output) {
    if (!value.is_string()) return false;
    const auto id = AssetId::parse(value.get<std::string>());
    if (!id || id.value().is_null()) return false;
    output = id.value();
    return true;
}

} // namespace

std::uint32_t SkillStore::rank(const AssetId& character, const AssetId& tree,
                               const std::string& node) const noexcept {
    const auto state = states_.find(character);
    if (state == states_.end()) return 0;
    const auto nodes = state->second.ranks.find(tree);
    if (nodes == state->second.ranks.end()) return 0;
    const auto found = nodes->second.find(node);
    return found == nodes->second.end() ? 0 : found->second;
}

bool SkillStore::has_ability(const AssetId& character, const AssetId& ability) const {
    const auto state = states_.find(character);
    if (state == states_.end() || ability.is_null()) return false;
    if (state->second.granted.contains(ability)) return true;
    for (const auto& [tree_id, nodes] : state->second.ranks) {
        const auto tree = core::find_skill_tree_definition(registry_, tree_id);
        if (!tree) continue;
        for (const auto& [node_id, rank] : nodes) {
            const auto* node = tree.value()->node(node_id);
            if (node && node->ability == ability) return true;
        }
    }
    return false;
}

Done SkillStore::can_learn_node(const AssetId& character, const AssetId& tree_id,
                                const std::string& node_id) const {
    const auto tree = usable(registry_, tree_id);
    if (!tree) return Done::failure(tree.error());
    const auto* node = tree.value()->node(node_id);
    if (!node) return event_reject("skills.node", "There is no such skill node.");
    // Conditions first: the handler may change the state checked below.
    const auto condition = condition_; // It may replace itself.
    for (const auto& name : node->conditions) {
        if (!condition || !condition(character, name)) {
            return event_reject("skills.condition", "A condition of the node is not met.");
        }
    }
    if (!node->requirements.empty()) {
        const auto requirements = requirements_; // It may replace itself.
        if (!requirements || !requirements(character, node->requirements)) {
            return event_reject("skills.requirement", "A requirement of the node is not met.");
        }
    }
    const auto* progression = progression_.find(character);
    if (!progression) {
        return event_reject("skills.unknown", "The character has no progression.");
    }
    if (rank(character, tree_id, node_id) >= node->max_rank) {
        return event_reject("skills.max_rank", "The node is at its highest rank.");
    }
    for (const auto& needed : node->prerequisites) {
        if (rank(character, tree_id, needed.node) < needed.rank) {
            return event_reject("skills.prerequisite", "A prerequisite is not learned.");
        }
    }
    const auto level = progression_.level(character);
    if (!level) return Done::failure(level.error());
    if (level.value() < node->level) {
        return event_reject("skills.level", "The character level is too low.");
    }
    if (progression->skill_points < static_cast<std::int64_t>(node->cost)) {
        return event_reject("skills.points", "Not enough skill points.");
    }
    if (!node->item_costs.empty() || !node->currency_costs.empty()) {
        const auto payer = payer_ ? payer_(character) : QuestRewardTarget{};
        const auto unpaid = [] {
            return event_reject("skills.cost", "The character cannot pay the cost.");
        };
        for (const auto& [item, quantity] : node->item_costs) {
            if (!payer.character || payer.character->inventory().count(item) < quantity) {
                return unpaid();
            }
        }
        for (const auto& [currency, amount] : node->currency_costs) {
            if (!payer.wallet || payer.wallet->balance(currency) < amount) return unpaid();
        }
    }
    return Done::success();
}

Done SkillStore::learn_node(const AssetId& character, const AssetId& tree_id,
                            const std::string& node_id) {
    if (paying_) return event_reject("skills.busy", "A node is being paid for.");
    if (const auto allowed = can_learn_node(character, tree_id, node_id); !allowed) {
        return allowed;
    }
    const auto tree = usable(registry_, tree_id);
    const auto* node = tree.value()->node(node_id);
    const bool had = has_ability(character, node->ability);
    if (!node->item_costs.empty() || !node->currency_costs.empty()) {
        const auto payer = payer_ ? payer_(character) : QuestRewardTarget{};
        paying_ = true;
        Done paid = Done::success();
        for (const auto& [item, quantity] : node->item_costs) {
            if (!paid) break;
            paid = payer.character ? payer.character->inventory().remove_item(item, quantity)
                                   : event_reject("skills.cost", "The payer is gone.");
        }
        for (const auto& [currency, amount] : node->currency_costs) {
            if (!paid) break;
            paid = payer.wallet ? payer.wallet->remove(currency, amount)
                                : event_reject("skills.cost", "The payer is gone.");
        }
        paying_ = false;
        if (!paid) return paid;
    }
    if (node->cost > 0) {
        if (const auto spent = progression_.spend_skill_points(character, node->cost); !spent) {
            return spent;
        }
    }
    const auto reached = ++states_[character].ranks[tree_id][node_id];
    pending_.push_back(SkillNodeLearned{character, tree_id, node_id, reached});
    if (!had && !node->ability.is_null()) {
        pending_.push_back(AbilityLearned{character, node->ability});
    }
    flush();
    return Done::success();
}

Done SkillStore::grant_ability(const AssetId& character, const AssetId& ability) {
    if (character.is_null()) {
        return event_reject("skills.character", "The character ID must not be null.");
    }
    if (!usable_ability(registry_, ability)) {
        return event_reject("skills.ability", "There is no such ability.");
    }
    // Recorded even if a node gave it, so that the source stays permanent.
    const bool had = has_ability(character, ability);
    states_[character].granted.insert(ability);
    if (!had) pending_.push_back(AbilityLearned{character, ability});
    flush();
    return Done::success();
}

void SkillStore::flush() {
    if (flushing_) return; // The outer call delivers them.
    flushing_ = true;
    while (!pending_.empty()) {
        const DomainNotification next = std::move(pending_.front());
        pending_.pop_front();
        if (sink_) sink_->publish(next);
    }
    flushing_ = false;
}

core::Result<std::string> SkillStore::serialize() const {
    Json characters = Json::array();
    for (const auto& [id, state] : states_) {
        Json trees = Json::array();
        for (const auto& [tree, nodes] : state.ranks) {
            trees.push_back({{"tree_id", tree.to_string()}, {"ranks", nodes}});
        }
        Json granted = Json::array();
        for (const auto& ability : state.granted) granted.push_back(ability.to_string());
        characters.push_back({{"character_id", id.to_string()},
                              {"trees", std::move(trees)},
                              {"abilities", std::move(granted)}});
    }
    const Json document = {{"format_version", 1},
                           {"skills", {{"characters", std::move(characters)}}}};
    try {
        return core::Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        return core::Result<std::string>::failure(unreadable().error());
    }
}

Done SkillStore::load(std::string_view serialized) {
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("skills")) {
        return unreadable();
    }
    const Json& skills = document["skills"];
    if (!skills.is_object() || !skills.contains("characters") ||
        !skills["characters"].is_array()) {
        return unreadable();
    }
    std::map<AssetId, SkillState> states;
    for (const auto& entry : skills["characters"]) {
        AssetId id;
        SkillState state;
        if (!entry.is_object() || !entry.contains("character_id") ||
            !read_id(entry["character_id"], id) || !entry.contains("trees") ||
            !entry["trees"].is_array() || !entry.contains("abilities") ||
            !entry["abilities"].is_array()) {
            return unreadable();
        }
        for (const auto& saved : entry["trees"]) {
            AssetId tree_id;
            if (!saved.is_object() || !saved.contains("tree_id") ||
                !read_id(saved["tree_id"], tree_id) || !saved.contains("ranks") ||
                !saved["ranks"].is_object() || state.ranks.contains(tree_id)) {
                return unreadable();
            }
            const auto tree = usable(registry_, tree_id);
            if (!tree) return Done::failure(tree.error());
            auto& ranks = state.ranks[tree_id];
            for (const auto& [node_id, value] : saved["ranks"].items()) {
                const auto* node = tree.value()->node(node_id);
                if (!node || !value.is_number_unsigned() || value.get<std::uint64_t>() == 0 ||
                    value.get<std::uint64_t>() > node->max_rank) {
                    return unreadable();
                }
                ranks[node_id] = value.get<std::uint32_t>();
            }
        }
        for (const auto& value : entry["abilities"]) {
            AssetId ability;
            if (!read_id(value, ability) || !usable_ability(registry_, ability) ||
                !state.granted.insert(ability).second) {
                return unreadable();
            }
        }
        if (!states.emplace(id, std::move(state)).second) return unreadable();
    }
    states_.swap(states);
    return Done::success();
}

void set_quest_requirements(SkillStore& skills, const QuestLog& log) {
    skills.set_requirement_handler([&log](const auto& character, const auto& requirements) {
        return log.meets(character, requirements);
    });
}

void set_ability_reward_handler(ProgressionStore& progression, SkillStore& skills) {
    progression.set_reward_handler("ability", [&skills](const auto& character, const auto& reward) {
        const std::int64_t before = skills.has_ability(character, reward.target) ? 1 : 0;
        const auto granted = skills.grant_ability(character, reward.target);
        return granted ? core::Result<RewardChange>::success({before, 1})
                       : core::Result<RewardChange>::failure(granted.error());
    });
}

void set_ability_reward_handler(QuestLog& log, SkillStore& skills) {
    log.set_reward_handler("ability", [&skills](const auto& owner, const auto& reward) {
        return skills.grant_ability(owner, reward.target);
    });
}

void set_skill_action_handlers(EventInterpreter& events, SkillStore& skills) {
    // An action that already has a handler keeps it.
    static_cast<void>(events.set_handler("ability.grant", [&skills](const ActionCall& call) {
        return detail::no_value(
            skills.grant_ability(call.actor, detail::argument<AssetId>(call, "ability")));
    }));
}

} // namespace retroforge::engine
