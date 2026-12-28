#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/progression_definition.hpp>
#include <retroforge/engine/domain_notification.hpp>
#include <retroforge/engine/event_interpreter.hpp>
#include <retroforge/engine/quest.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace retroforge::engine {

// The mutable progression of one character. The level is not stored: it always
// follows from the experience and the definition.
struct ProgressionState {
    core::AssetId definition_id{};
    std::int64_t experience{};
    std::int64_t skill_points{};
    std::set<std::string> claimed_rewards; // Reward IDs.
    std::set<core::AssetId> deliveries;    // Awards already counted.
};

// Grants one reward. It must succeed completely or change nothing, and must not
// throw.
using LevelRewardHandler =
    std::function<core::Result<RewardChange>(const core::AssetId& character,
                                            const core::LevelReward&)>;

// Experience and levels of the characters in one playthrough, by character
// instance ID. Who controls a character does not matter. A failed operation
// changes nothing.
//
// An award grants the rewards of the levels it reaches, in level order and then
// definition order. A reward that fails stays unclaimed until claim_rewards
// succeeds. Notifications are published after the change and its rewards. The
// sink and handlers may call back into the store (except load). The registry
// and sink must outlive the store. Not thread safe.
class ProgressionStore {
public:
    explicit ProgressionStore(const core::AssetRegistry& registry) : registry_(registry) {}
    ProgressionStore(const ProgressionStore&) = delete; // A copy would duplicate rewards.
    ProgressionStore& operator=(const ProgressionStore&) = delete;

    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }
    // Replaces any handler for the type; an empty handler removes it.
    // "skill_points" is built in and ignores handlers.
    void set_reward_handler(const std::string& type, LevelRewardHandler handler);

    // Starts a character at level 1 with no experience.
    [[nodiscard]] core::Result<void> add(const core::AssetId& character,
                                         const core::AssetId& definition_id);
    // Null if the character was not added. Valid until load.
    [[nodiscard]] const ProgressionState* find(const core::AssetId& character) const noexcept;
    [[nodiscard]] core::Result<std::uint32_t> level(const core::AssetId& character) const;

    // The one way experience is gained. A delivery ID, if set, counts once per
    // character.
    [[nodiscard]] core::Result<void> award(const core::AssetId& character, std::int64_t amount,
                                           const std::string& source = {},
                                           const core::AssetId& delivery = {});
    // Awards the definition's named amount; the name is the source.
    [[nodiscard]] core::Result<void> award_rule(const core::AssetId& character,
                                                const std::string& rule,
                                                const core::AssetId& delivery = {});
    // Takes points from the character; fails if there are not enough. Publishes
    // nothing.
    [[nodiscard]] core::Result<void> spend_skill_points(const core::AssetId& character,
                                                        std::int64_t amount);
    // Grants unclaimed rewards of reached levels; returns the first failure.
    [[nodiscard]] core::Result<void> claim_rewards(const core::AssetId& character);

    // Every character as JSON. Save it with the characters that hold the
    // rewards.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces all state with saved state, granting and publishing nothing.
    // Fails while a reward handler is running.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    using States = std::map<core::AssetId, ProgressionState>;

    // Rewards of levels above "above" and up to the current level.
    [[nodiscard]] core::Result<void> grant(const core::AssetId& character, std::uint32_t above);
    void flush();

    const core::AssetRegistry& registry_;
    IDomainNotificationSink* sink_{};
    std::map<std::string, LevelRewardHandler> handlers_;
    States states_;
    std::deque<DomainNotification> pending_;
    bool flushing_{};
    int granting_{};
};

// Registers the item, currency, statistic and reputation handlers. The store
// must outlive the progression store.
void set_standard_level_reward_handlers(
    ProgressionStore& progression,
    std::function<QuestRewardTarget(const core::AssetId& character)> targets,
    ReputationStore& reputation);

// Lets quests award experience through rewards of type "experience". The
// progression store must outlive the log.
void set_experience_reward_handler(QuestLog& log, ProgressionStore& progression);

// Handles the "experience.award" action for the actor. The progression store
// must outlive the interpreter.
void set_progression_action_handlers(EventInterpreter& events, ProgressionStore& progression);

} // namespace retroforge::engine
