#include <retroforge/engine/quest.hpp>

#include <retroforge/core/item_definition.hpp>

#include <algorithm>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using core::QuestData;
using core::QuestObjective;
using core::QuestObjectiveType;
using core::QuestRequirement;
using core::QuestRequirementType;
using core::QuestStatus;
using core::QuestStep;
using Done = core::Result<void>;
using Json = nlohmann::ordered_json;

constexpr const char* status_names[] = {"available", "active", "completed", "failed", "abandoned"};

core::Error error(const char* code, const char* message,
                  core::ErrorCategory category = core::ErrorCategory::invalid_argument) {
    return {category, code, message};
}

Done reject(const char* code, const char* message) {
    return Done::failure(error(code, message));
}

core::Error unreadable_error() {
    return error("quest.invalid_document", "The quest document is invalid.",
                 core::ErrorCategory::serialization);
}

bool is_open(QuestStatus status) {
    return status == QuestStatus::available || status == QuestStatus::active;
}

bool from_state(QuestObjectiveType type) {
    return type == QuestObjectiveType::item_collection ||
           type == QuestObjectiveType::quest_state || type == QuestObjectiveType::reputation;
}

std::uint64_t progress_of(const QuestInstance& instance, const std::string& objective) {
    const auto found = instance.progress.find(objective);
    return found == instance.progress.end() ? 0 : found->second;
}

bool done(const QuestInstance& instance, const QuestObjective& objective) {
    return progress_of(instance, objective.id) >= objective.count;
}

bool step_completed(const QuestInstance& instance, const std::string& step) {
    return std::find(instance.completed_steps.begin(), instance.completed_steps.end(), step) !=
           instance.completed_steps.end();
}

template <typename Steps>
auto find_step(Steps& steps, const std::string& id) {
    return std::find_if(steps.begin(), steps.end(),
                        [&](const QuestStep& step) { return step.id == id; });
}

// The incomplete objectives of the current step that may progress now.
std::vector<QuestObjective> accepting(const QuestInstance& instance, const QuestData& data) {
    std::vector<QuestObjective> found;
    const auto step = find_step(data.steps, instance.current_step);
    if (instance.status != QuestStatus::active || step == data.steps.end()) return found;
    for (const auto& objective : step->objectives) {
        if (done(instance, objective)) continue;
        found.push_back(objective);
        if (step->sequential) break;
    }
    return found;
}

QuestRef ref(const QuestInstance& instance, QuestStatus before) {
    return {instance.id, instance.definition_id, instance.owner_id, before, instance.status};
}

} // namespace

std::uint64_t CharacterQuestContext::item_count(const core::AssetId& owner,
                                                const core::AssetId& item) const {
    const Character* character = characters_ ? characters_(owner) : nullptr;
    return character ? character->inventory().count(item) : 0;
}

std::optional<std::int64_t> CharacterQuestContext::statistic(const core::AssetId& owner,
                                                             const std::string& name) const {
    const Character* character = characters_ ? characters_(owner) : nullptr;
    if (!character) return std::nullopt;
    const auto statistics = character->statistics();
    if (!statistics) return std::nullopt;
    const auto found = statistics.value().find(name);
    if (found == statistics.value().end()) return std::nullopt;
    return found->second;
}

bool CharacterQuestContext::world_flag(const core::AssetId& owner, const std::string& key) const {
    return flags_ && flags_(owner, key);
}

void QuestLog::set_reward_handler(const std::string& type, QuestRewardHandler handler) {
    if (handler) {
        handlers_[type] = std::move(handler);
    } else {
        handlers_.erase(type);
    }
}

core::Result<QuestData> QuestLog::merged(const QuestInstance& instance) const {
    using Found = core::Result<QuestData>;
    if (instance.definition_id.is_null()) return Found::success(instance.content);
    const auto definition = core::find_quest_definition(registry_, instance.definition_id);
    if (!definition) return Found::failure(definition.error());
    QuestData data = definition.value()->data();
    for (const auto& added : instance.content.steps) {
        const auto step = find_step(data.steps, added.id);
        if (step == data.steps.end()) {
            data.steps.push_back(added);
        } else {
            step->objectives.insert(step->objectives.end(), added.objectives.begin(),
                                    added.objectives.end());
        }
    }
    return Found::success(std::move(data));
}

Done QuestLog::check_references(const QuestData& data) const {
    const auto item = [&](const core::AssetId& id) -> Done {
        const auto found = core::find_item_definition(registry_, id);
        return found ? Done::success() : Done::failure(found.error());
    };
    const auto quest = [&](const core::AssetId& id) -> Done {
        const auto found = core::find_quest_definition(registry_, id);
        return found ? Done::success() : Done::failure(found.error());
    };
    const auto reputation = [&](const core::AssetId& id,
                                const std::optional<std::string>& level) -> Done {
        const auto found = core::find_reputation_definition(registry_, id);
        if (!found) return Done::failure(found.error());
        if (level && !found.value()->level(*level)) {
            return reject("quest.reference", "The reputation level does not exist.");
        }
        return Done::success();
    };
    const auto requirements = [&](const std::vector<QuestRequirement>& needs) -> Done {
        for (const auto& need : needs) {
            Done valid = Done::success();
            if (need.type == QuestRequirementType::item) valid = item(need.target);
            if (need.type == QuestRequirementType::quest_status) valid = quest(need.target);
            if (need.type == QuestRequirementType::reputation) {
                valid = reputation(need.target, need.level);
            }
            if (!valid) return valid;
        }
        return Done::success();
    };

    if (const auto valid = requirements(data.requirements); !valid) return valid;
    for (const auto& step : data.steps) {
        for (const auto& objective : step.objectives) {
            Done valid = Done::success();
            if (objective.type == QuestObjectiveType::item_collection) {
                valid = item(objective.target);
            }
            if (objective.type == QuestObjectiveType::quest_state) valid = quest(objective.target);
            if (objective.type == QuestObjectiveType::reputation) {
                valid = reputation(objective.target, objective.level);
            }
            if (!valid) return valid;
        }
        for (const auto& branch : step.branches) {
            if (const auto valid = requirements(branch.requirements); !valid) return valid;
        }
    }
    for (const auto& reward : data.rewards) {
        Done valid = Done::success();
        if (reward.type == "item") valid = item(reward.target);
        if (reward.type == "reputation") valid = reputation(reward.target, std::nullopt);
        if (reward.type == "currency") {
            const auto found = core::find_currency_definition(registry_, reward.target);
            if (!found) valid = Done::failure(found.error());
        }
        if (!valid) return valid;
    }
    return Done::success();
}

bool QuestLog::has_quest(const core::AssetId& owner, const core::AssetId& definition_id,
                         QuestStatus status) const {
    return std::any_of(instances_.begin(), instances_.end(), [&](const auto& entry) {
        const QuestInstance& instance = entry.second;
        return instance.owner_id == owner && instance.definition_id == definition_id &&
               instance.status == status;
    });
}

bool QuestLog::met(const core::AssetId& owner,
                   const std::vector<QuestRequirement>& requirements) const {
    return std::all_of(requirements.begin(), requirements.end(), [&](const auto& need) {
        switch (need.type) {
        case QuestRequirementType::quest_status:
            return has_quest(owner, need.target, need.status);
        case QuestRequirementType::item:
            return need.minimum && context_.item_count(owner, need.target) >=
                   static_cast<std::uint64_t>(*need.minimum);
        case QuestRequirementType::statistic: {
            const auto value = context_.statistic(owner, need.key);
            return value && (!need.minimum || *value >= *need.minimum) &&
                   (!need.maximum || *value <= *need.maximum);
        }
        case QuestRequirementType::reputation: {
            const auto result = reputation_.meets(
                owner, {need.target, need.minimum, need.maximum, need.level});
            return result && result.value();
        }
        case QuestRequirementType::world: return context_.world_flag(owner, need.key);
        }
        return false;
    });
}

core::Result<bool> QuestLog::is_available(const core::AssetId& owner,
                                          const core::AssetId& definition_id) const {
    using Met = core::Result<bool>;
    if (owner.is_null()) {
        return Met::failure(error("quest.owner", "The owner ID must not be null."));
    }
    const auto definition = core::find_quest_definition(registry_, definition_id);
    if (!definition) return Met::failure(definition.error());
    if (const auto valid = definition.value()->validate(); !valid) {
        return Met::failure(valid.error());
    }
    const QuestData& data = definition.value()->data();
    if (const auto valid = check_references(data); !valid) return Met::failure(valid.error());
    const bool taken = has_quest(owner, definition_id, QuestStatus::available) ||
                       has_quest(owner, definition_id, QuestStatus::active) ||
                       (!data.repeatable &&
                        has_quest(owner, definition_id, QuestStatus::completed));
    return Met::success(!taken && met(owner, data.requirements));
}

core::Result<core::AssetId> QuestLog::create(QuestInstance instance) {
    const auto id = core::AssetId::generate();
    if (!id) return id;
    instance.id = id.value();
    const auto& stored = instances_.emplace(id.value(), std::move(instance)).first->second;
    pending_.push_back(QuestAvailable{ref(stored, QuestStatus::available)});
    flush();
    return id;
}

core::Result<core::AssetId> QuestLog::offer(const core::AssetId& owner,
                                            const core::AssetId& definition_id) {
    using Made = core::Result<core::AssetId>;
    const auto available = is_available(owner, definition_id);
    if (!available) return Made::failure(available.error());
    if (!available.value()) {
        return Made::failure(error("quest.unavailable", "The quest is not available."));
    }
    QuestInstance instance;
    instance.definition_id = definition_id;
    instance.owner_id = owner;
    return create(std::move(instance));
}

core::Result<core::AssetId> QuestLog::create_runtime(const core::AssetId& owner, QuestData data) {
    using Made = core::Result<core::AssetId>;
    if (owner.is_null()) {
        return Made::failure(error("quest.owner", "The owner ID must not be null."));
    }
    if (const auto valid = core::validate_quest_data(data); !valid) {
        return Made::failure(valid.error());
    }
    if (const auto valid = check_references(data); !valid) return Made::failure(valid.error());
    if (const auto text = core::serialize_quest_data(data); !text) {
        return Made::failure(text.error());
    }
    if (!met(owner, data.requirements)) {
        return Made::failure(error("quest.unavailable", "The quest is not available."));
    }
    QuestInstance instance;
    instance.owner_id = owner;
    instance.content = std::move(data);
    return create(std::move(instance));
}

core::Result<QuestInstance*> QuestLog::open(const core::AssetId& id) {
    using Found = core::Result<QuestInstance*>;
    const auto found = instances_.find(id);
    if (found == instances_.end()) {
        return Found::failure(error("quest.unknown", "There is no such quest instance."));
    }
    if (!is_open(found->second.status)) {
        return Found::failure(error("quest.transition", "The quest has already ended."));
    }
    return Found::success(&found->second);
}

void QuestLog::set_status(QuestInstance& instance, QuestStatus status) {
    const auto before = instance.status;
    instance.status = status;
    const auto change = ref(instance, before);
    switch (status) {
    case QuestStatus::available: break;
    case QuestStatus::active: pending_.push_back(QuestActivated{change}); break;
    case QuestStatus::completed:
        pending_.push_back(QuestCompleted{change});
        rewarding_.push_back(instance.id);
        break;
    case QuestStatus::failed: pending_.push_back(QuestFailed{change}); break;
    case QuestStatus::abandoned: pending_.push_back(QuestAbandoned{change}); break;
    }
}

Done QuestLog::activate(const core::AssetId& id) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    if (instance.status != QuestStatus::available) {
        return reject("quest.transition", "The quest is already active.");
    }
    const auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    if (!met(instance.owner_id, data.value().requirements)) {
        return reject("quest.unavailable", "The quest requirements are not met.");
    }
    instance.current_step = data.value().steps.front().id;
    set_status(instance, QuestStatus::active);
    settle(instance.owner_id);
    flush();
    return Done::success();
}

Done QuestLog::close(const core::AssetId& id, QuestStatus status) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    if (status == QuestStatus::completed && instance.status != QuestStatus::active) {
        return reject("quest.transition", "Only an active quest can be completed.");
    }
    set_status(instance, status);
    settle(instance.owner_id);
    flush();
    return Done::success();
}

Done QuestLog::complete(const core::AssetId& id) { return close(id, QuestStatus::completed); }
Done QuestLog::fail(const core::AssetId& id) { return close(id, QuestStatus::failed); }
Done QuestLog::abandon(const core::AssetId& id) { return close(id, QuestStatus::abandoned); }

void QuestLog::set_progress(QuestInstance& instance, const QuestObjective& objective,
                            std::uint64_t value) {
    const auto before = progress_of(instance, objective.id);
    value = std::min(value, objective.count);
    if (value == before) return;
    if (value == 0) {
        instance.progress.erase(objective.id);
    } else {
        instance.progress[objective.id] = value;
    }
    const auto quest = ref(instance, instance.status);
    pending_.push_back(
        QuestProgressed{quest, instance.current_step, objective.id, before, value});
    if (value == objective.count) {
        pending_.push_back(
            QuestObjectiveCompleted{quest, instance.current_step, objective.id});
    }
}

// Updates checked objectives and moves through completed steps.
bool QuestLog::advance(QuestInstance& instance) {
    if (instance.status != QuestStatus::active) return false;
    const auto found = merged(instance);
    if (!found) return false;
    const QuestData& data = found.value();
    bool changed = false;
    for (;;) {
        const auto step = find_step(data.steps, instance.current_step);
        if (step == data.steps.end()) return changed;
        bool all = true;
        for (const auto& objective : step->objectives) {
            if (!done(instance, objective) && from_state(objective.type)) {
                std::uint64_t value = 0;
                if (objective.type == QuestObjectiveType::item_collection) {
                    value = context_.item_count(instance.owner_id, objective.target);
                } else if (objective.type == QuestObjectiveType::quest_state) {
                    value = has_quest(instance.owner_id, objective.target, objective.status);
                } else {
                    const auto result = reputation_.meets(
                        instance.owner_id, {objective.target, objective.minimum,
                                            objective.maximum, objective.level});
                    value = result && result.value();
                }
                const auto before = progress_of(instance, objective.id);
                set_progress(instance, objective, value);
                changed = changed || before != progress_of(instance, objective.id);
            }
            if (!done(instance, objective)) {
                all = false;
                if (step->sequential) break;
            }
        }
        if (!all) return changed;
        if (!step_completed(instance, step->id)) {
            instance.completed_steps.push_back(step->id);
            pending_.push_back(
                QuestStepCompleted{ref(instance, instance.status), step->id});
            changed = true;
        }
        std::string next;
        if (!step->final) {
            if (!step->branches.empty()) {
                const auto branch = std::find_if(
                    step->branches.begin(), step->branches.end(), [&](const auto& entry) {
                        return !entry.choice && met(instance.owner_id, entry.requirements);
                    });
                if (branch == step->branches.end()) return changed; // Waits.
                next = branch->step;
            } else if (step + 1 != data.steps.end()) {
                next = (step + 1)->id;
            }
        }
        if (next.empty()) {
            set_status(instance, QuestStatus::completed);
            return true;
        }
        instance.current_step = next;
        changed = true;
    }
}

void QuestLog::settle(const core::AssetId& owner) {
    // Repeats because one quest's state can satisfy another's objective. Steps
    // and statuses only move forward, so this ends.
    bool changed = true;
    while (changed) {
        changed = false;
        for (auto& [id, instance] : instances_) {
            if (instance.owner_id == owner) changed = advance(instance) || changed;
        }
    }
}

Done QuestLog::progress(const core::AssetId& id, const std::string& objective,
                        std::uint64_t amount) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    const auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    for (const auto& entry : accepting(instance, data.value())) {
        if (entry.id != objective || from_state(entry.type)) continue;
        const auto before = progress_of(instance, entry.id);
        set_progress(instance, entry,
                     before + std::min(amount, entry.count - before)); // No overflow.
        settle(instance.owner_id);
        flush();
        return Done::success();
    }
    return reject("quest.objective", "The objective is not accepting progress.");
}

Done QuestLog::report(const core::AssetId& owner, const QuestSignal& signal) {
    if (owner.is_null()) return reject("quest.owner", "The owner ID must not be null.");
    if (from_state(signal.type) || signal.count == 0) {
        return reject("quest.signal", "The signal type or count is invalid.");
    }
    for (auto& [id, instance] : instances_) {
        if (instance.owner_id != owner || instance.status != QuestStatus::active) continue;
        if (!signal.delivery_id.is_null() && instance.deliveries.contains(signal.delivery_id)) {
            continue;
        }
        const auto data = merged(instance);
        if (!data) continue;
        for (const auto& objective : accepting(instance, data.value())) {
            if (objective.type != signal.type || objective.target != signal.target ||
                objective.key != signal.key) {
                continue;
            }
            const auto before = progress_of(instance, objective.id);
            set_progress(instance, objective,
                         before + std::min(signal.count, objective.count - before));
            if (!signal.delivery_id.is_null()) instance.deliveries.insert(signal.delivery_id);
        }
    }
    settle(owner);
    flush();
    return Done::success();
}

void QuestLog::refresh(const core::AssetId& owner) {
    settle(owner);
    flush();
}

Done QuestLog::complete_step(const core::AssetId& id) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    if (instance.status != QuestStatus::active) {
        return reject("quest.transition", "The quest is not active.");
    }
    const auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    const auto step = find_step(data.value().steps, instance.current_step);
    if (step == data.value().steps.end() || step_completed(instance, step->id)) {
        return reject("quest.step", "The current step cannot be completed.");
    }
    for (const auto& objective : step->objectives) {
        set_progress(instance, objective, objective.count);
    }
    settle(instance.owner_id);
    flush();
    return Done::success();
}

Done QuestLog::choose_branch(const core::AssetId& id, const std::string& target) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    const auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    const auto step = find_step(data.value().steps, instance.current_step);
    if (instance.status == QuestStatus::active && step != data.value().steps.end() &&
        step_completed(instance, step->id)) {
        for (const auto& branch : step->branches) {
            if (branch.choice && branch.step == target &&
                met(instance.owner_id, branch.requirements)) {
                instance.current_step = target;
                settle(instance.owner_id);
                flush();
                return Done::success();
            }
        }
    }
    return reject("quest.branch", "That branch cannot be chosen now.");
}

Done QuestLog::grant(const core::AssetId& id) {
    const auto found = instances_.find(id);
    if (found == instances_.end() || found->second.status != QuestStatus::completed) {
        return reject("quest.transition", "The quest is not completed.");
    }
    QuestInstance& instance = found->second; // Stable: load is refused meanwhile.
    const auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    Done result = Done::success();
    ++granting_;
    for (const auto& reward : data.value().rewards) {
        // Claimed before the call, so a re-entrant claim cannot repeat it.
        if (!instance.claimed_rewards.insert(reward.id).second) continue;
        const auto handler = handlers_.find(reward.type);
        Done granted = reject("quest.reward_handler", "No handler grants this reward type.");
        if (handler != handlers_.end()) {
            const auto call = handler->second; // It may replace itself.
            granted = call(instance.owner_id, reward);
        }
        if (!granted) {
            instance.claimed_rewards.erase(reward.id);
            if (result) result = granted;
        }
    }
    --granting_;
    return result;
}

Done QuestLog::claim_rewards(const core::AssetId& id) {
    const auto result = grant(id);
    if (instances_.contains(id)) refresh(instances_.at(id).owner_id);
    return result;
}

// Grants queued rewards, then delivers notifications. Nested calls leave the
// work to the outermost one.
void QuestLog::flush() {
    if (flushing_ || granting_ > 0) return;
    flushing_ = true;
    while (!rewarding_.empty() || !pending_.empty()) {
        if (!rewarding_.empty()) {
            const auto id = rewarding_.front();
            rewarding_.pop_front();
            // A failed reward stays unclaimed for claim_rewards to report.
            static_cast<void>(grant(id));
            settle(instances_.at(id).owner_id); // Rewards change checked state.
        } else {
            const DomainNotification next = std::move(pending_.front());
            pending_.pop_front();
            if (sink_) sink_->publish(next);
        }
    }
    flushing_ = false;
}

core::Result<void> QuestLog::add_step(const core::AssetId& id, QuestStep step) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    data.value().steps.push_back(step);
    if (const auto valid = core::validate_quest_data(data.value()); !valid) return valid;
    if (const auto valid = check_references(data.value()); !valid) return valid;
    if (const auto text = core::serialize_quest_data(data.value()); !text) {
        return Done::failure(text.error());
    }
    instance.content.steps.push_back(std::move(step));
    settle(instance.owner_id);
    flush();
    return Done::success();
}

core::Result<void> QuestLog::add_objective(const core::AssetId& id, const std::string& step_id,
                                           QuestObjective objective) {
    const auto found = open(id);
    if (!found) return Done::failure(found.error());
    QuestInstance& instance = *found.value();
    auto data = merged(instance);
    if (!data) return Done::failure(data.error());
    const auto step = find_step(data.value().steps, step_id);
    if (step == data.value().steps.end() || step_completed(instance, step_id)) {
        return reject("quest.step", "The step is unknown or completed.");
    }
    step->objectives.push_back(objective);
    if (const auto valid = core::validate_quest_data(data.value()); !valid) return valid;
    if (const auto valid = check_references(data.value()); !valid) return valid;
    if (const auto text = core::serialize_quest_data(data.value()); !text) {
        return Done::failure(text.error());
    }
    auto added = find_step(instance.content.steps, step_id);
    if (added == instance.content.steps.end()) {
        QuestStep extension;
        extension.id = step_id;
        instance.content.steps.push_back(std::move(extension));
        added = instance.content.steps.end() - 1;
    }
    added->objectives.push_back(std::move(objective));
    settle(instance.owner_id);
    flush();
    return Done::success();
}

const QuestInstance* QuestLog::find(const core::AssetId& id) const noexcept {
    const auto found = instances_.find(id);
    return found == instances_.end() ? nullptr : &found->second;
}

std::vector<core::AssetId> QuestLog::quests(const core::AssetId& owner) const {
    std::vector<core::AssetId> ids;
    for (const auto& [id, instance] : instances_) {
        if (instance.owner_id == owner) ids.push_back(id);
    }
    return ids;
}

core::Result<QuestData> QuestLog::data(const core::AssetId& id) const {
    const auto* instance = find(id);
    if (!instance) {
        return core::Result<QuestData>::failure(
            error("quest.unknown", "There is no such quest instance."));
    }
    return merged(*instance);
}

core::Result<std::string> QuestLog::serialize() const {
    using Saved = core::Result<std::string>;
    Json instances = Json::array();
    for (const auto& [id, instance] : instances_) {
        const auto content = core::serialize_quest_data(instance.content);
        if (!content) return content;
        Json deliveries = Json::array();
        for (const auto& delivery : instance.deliveries) deliveries.push_back(delivery.to_string());
        instances.push_back(
            {{"instance_id", id.to_string()},
             {"definition_id", instance.definition_id.is_null()
                                   ? Json()
                                   : Json(instance.definition_id.to_string())},
             {"owner_id", instance.owner_id.to_string()},
             {"status", status_names[static_cast<std::size_t>(instance.status)]},
             {"current_step", instance.current_step},
             {"completed_steps", instance.completed_steps},
             {"progress", instance.progress},
             {"claimed_rewards", instance.claimed_rewards},
             {"deliveries", std::move(deliveries)},
             {"content", Json::parse(content.value())}});
    }
    const Json document = {{"format_version", 1}, {"quests", {{"instances", instances}}}};
    try {
        return Saved::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        return Saved::failure(unreadable_error());
    }
}

core::Result<void> QuestLog::load(std::string_view serialized) {
    if (flushing_ || granting_ > 0) {
        return reject("quest.busy", "Quests cannot be loaded from a sink or reward handler.");
    }
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    Instances loaded;
    try {
        if (document.at("format_version") != 1) return Done::failure(unreadable_error());
        const Json& entries = document.at("quests").at("instances");
        if (!entries.is_array()) return Done::failure(unreadable_error());
        const auto parse_id = [](const Json& value, core::AssetId& output) {
            const auto id = core::AssetId::parse(value.get<std::string>());
            if (!id || id.value().is_null()) return false;
            output = id.value();
            return true;
        };
        for (const Json& entry : entries) {
            QuestInstance instance;
            const Json& definition = entry.at("definition_id");
            const auto status = entry.at("status").get<std::string>();
            const auto* name = std::find(std::begin(status_names), std::end(status_names), status);
            if (!parse_id(entry.at("instance_id"), instance.id) ||
                !parse_id(entry.at("owner_id"), instance.owner_id) ||
                (!definition.is_null() && !parse_id(definition, instance.definition_id)) ||
                name == std::end(status_names)) {
                return Done::failure(unreadable_error());
            }
            instance.status = static_cast<QuestStatus>(name - std::begin(status_names));
            instance.current_step = entry.at("current_step").get<std::string>();
            instance.completed_steps =
                entry.at("completed_steps").get<std::vector<std::string>>();
            for (const auto& [objective, value] : entry.at("progress").items()) {
                if (!value.is_number_unsigned()) return Done::failure(unreadable_error());
                instance.progress[objective] = value.get<std::uint64_t>();
            }
            instance.claimed_rewards =
                entry.at("claimed_rewards").get<std::set<std::string>>();
            for (const Json& value : entry.at("deliveries")) {
                core::AssetId delivery;
                if (!parse_id(value, delivery)) return Done::failure(unreadable_error());
                instance.deliveries.insert(delivery);
            }
            auto content = core::parse_quest_data(entry.at("content").dump());
            if (!content) return Done::failure(content.error());
            instance.content = std::move(content.value());

            // The state must fit the quest as it is defined now.
            const auto data = merged(instance);
            if (!data) return Done::failure(data.error());
            const QuestData& quest = data.value();
            if (const auto valid = core::validate_quest_data(quest); !valid) return valid;
            if (const auto valid = check_references(quest); !valid) return valid;
            std::set<std::string> steps;
            std::map<std::string, std::uint64_t> objectives;
            std::set<std::string> rewards;
            for (const auto& step : quest.steps) {
                steps.insert(step.id);
                for (const auto& objective : step.objectives) {
                    objectives[objective.id] = objective.count;
                }
            }
            for (const auto& reward : quest.rewards) rewards.insert(reward.id);
            const std::set<std::string> completed(instance.completed_steps.begin(),
                                                  instance.completed_steps.end());
            bool valid = completed.size() == instance.completed_steps.size() &&
                         (instance.current_step.empty()
                              ? instance.status != QuestStatus::active
                              : steps.contains(instance.current_step)) &&
                         std::includes(steps.begin(), steps.end(), completed.begin(),
                                       completed.end()) &&
                         (instance.status == QuestStatus::completed ||
                          instance.claimed_rewards.empty());
            for (const auto& [objective, value] : instance.progress) {
                const auto found = objectives.find(objective);
                valid = valid && found != objectives.end() && value <= found->second;
            }
            for (const auto& reward : instance.claimed_rewards) {
                valid = valid && rewards.contains(reward);
            }
            const auto id = instance.id;
            if (!valid || !loaded.emplace(id, std::move(instance)).second) {
                return Done::failure(unreadable_error());
            }
        }
    } catch (const nlohmann::json::exception&) {
        return Done::failure(unreadable_error());
    }
    instances_.swap(loaded);
    return Done::success();
}

void set_standard_reward_handlers(
    QuestLog& log, std::function<QuestRewardTarget(const core::AssetId& owner)> targets,
    ReputationStore& reputation) {
    const auto missing = [] {
        return reject("quest.reward_target", "The owner cannot receive this reward.");
    };
    log.set_reward_handler("item", [targets, missing](const auto& owner, const auto& reward) {
        Character* character = targets ? targets(owner).character : nullptr;
        if (!character) return missing();
        return character->inventory().add(reward.target,
                                          static_cast<std::uint32_t>(reward.amount));
    });
    log.set_reward_handler("currency", [targets, missing](const auto& owner, const auto& reward) {
        Wallet* wallet = targets ? targets(owner).wallet : nullptr;
        if (!wallet) return missing();
        return wallet->add(reward.target, static_cast<std::uint64_t>(reward.amount));
    });
    log.set_reward_handler("statistic", [targets, missing](const auto& owner, const auto& reward) {
        Character* character = targets ? targets(owner).character : nullptr;
        if (!character) return missing();
        using Limits = std::numeric_limits<std::int64_t>;
        const auto& base = character->base_statistics();
        const auto found = base.find(reward.key);
        const std::int64_t value = found == base.end() ? 0 : found->second;
        if ((reward.amount > 0 && value > Limits::max() - reward.amount) ||
            (reward.amount < 0 && value < Limits::min() - reward.amount)) {
            return reject("quest.reward_overflow", "The statistic would overflow.");
        }
        return character->set_statistic(reward.key, value + reward.amount);
    });
    log.set_reward_handler("reputation", [&reputation](const auto& owner, const auto& reward) {
        if (reward.amount > 0) {
            return reputation.increase(owner, reward.target,
                                       static_cast<std::uint64_t>(reward.amount));
        }
        // Negated as unsigned, so the lowest value does not overflow.
        return reputation.decrease(owner, reward.target,
                                   0U - static_cast<std::uint64_t>(reward.amount));
    });
}

} // namespace retroforge::engine
