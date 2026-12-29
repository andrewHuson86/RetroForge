#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/quest_definition.hpp>
#include <retroforge/engine/character.hpp>
#include <retroforge/engine/currency.hpp>
#include <retroforge/engine/domain_notification.hpp>
#include <retroforge/engine/reputation.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// What quests need to know about the game.
class IQuestContext {
public:
    virtual ~IQuestContext() = default;
    [[nodiscard]] virtual std::uint64_t item_count(const core::AssetId& owner,
                                                   const core::AssetId& item) const = 0;
    // Empty if the owner has no such statistic.
    [[nodiscard]] virtual std::optional<std::int64_t> statistic(const core::AssetId& owner,
                                                                const std::string& name) const = 0;
    [[nodiscard]] virtual bool world_flag(const core::AssetId& owner,
                                          const std::string& key) const = 0;
};

// Answers from the owner's character. Statistics include equipment.
class CharacterQuestContext final : public IQuestContext {
public:
    using Characters = std::function<Character*(const core::AssetId& owner)>;
    using Flags = std::function<bool(const core::AssetId& owner, const std::string& key)>;

    explicit CharacterQuestContext(Characters characters, Flags flags = {})
        : characters_(std::move(characters)), flags_(std::move(flags)) {}

    [[nodiscard]] std::uint64_t item_count(const core::AssetId& owner,
                                           const core::AssetId& item) const override;
    [[nodiscard]] std::optional<std::int64_t> statistic(const core::AssetId& owner,
                                                        const std::string& name) const override;
    [[nodiscard]] bool world_flag(const core::AssetId& owner,
                                  const std::string& key) const override;

private:
    Characters characters_;
    Flags flags_;
};

// Something that happened, matched against objectives by type, target and key.
struct QuestSignal {
    core::QuestObjectiveType type{core::QuestObjectiveType::interaction};
    core::AssetId target{};
    std::string key;
    std::uint64_t count{1};
    // If set, a quest instance counts this delivery only once.
    core::AssetId delivery_id{};
};

// The mutable state of one quest.
struct QuestInstance {
    core::AssetId id{};
    core::AssetId definition_id{}; // Null for a runtime-created quest.
    core::AssetId owner_id{};
    core::QuestStatus status{core::QuestStatus::available};
    std::string current_step; // Empty until activated.
    std::vector<std::string> completed_steps;
    std::map<std::string, std::uint64_t> progress; // By objective ID.
    std::set<std::string> claimed_rewards;
    std::set<core::AssetId> deliveries;
    // The whole runtime quest, or steps and objectives added to a definition.
    core::QuestData content;
};

// Grants one reward. It must succeed completely or change nothing, and must not
// throw.
using QuestRewardHandler = std::function<core::Result<void>(const core::AssetId& owner,
                                                            const core::QuestReward& reward)>;

// The quests of one playthrough. A failed operation changes nothing.
//
// Completing a quest grants its rewards at once; a reward that fails stays
// unclaimed until claim_rewards succeeds. Notifications are published after
// the change and its rewards. The sink and handlers may call back into the log
// (except load). The registry, context, reputation store and sink must outlive
// the log. Not thread safe.
class QuestLog {
public:
    QuestLog(const core::AssetRegistry& registry, const IQuestContext& context,
             const ReputationStore& reputation)
        : registry_(registry), context_(context), reputation_(reputation) {}
    QuestLog(const QuestLog&) = delete; // A copy would duplicate rewards.
    QuestLog& operator=(const QuestLog&) = delete;

    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }
    // Replaces any handler for the type; an empty handler removes it.
    void set_reward_handler(const std::string& type, QuestRewardHandler handler);

    // Whether the owner meets every requirement now.
    [[nodiscard]] bool meets(const core::AssetId& owner,
                             const std::vector<core::QuestRequirement>& requirements) const {
        return met(owner, requirements);
    }

    // Whether offer would succeed.
    [[nodiscard]] core::Result<bool> is_available(const core::AssetId& owner,
                                                  const core::AssetId& definition_id) const;
    // Creates an available instance and returns its ID.
    [[nodiscard]] core::Result<core::AssetId> offer(const core::AssetId& owner,
                                                    const core::AssetId& definition_id);
    [[nodiscard]] core::Result<core::AssetId> create_runtime(const core::AssetId& owner,
                                                             core::QuestData data);

    // available -> active; checks the requirements again.
    [[nodiscard]] core::Result<void> activate(const core::AssetId& id);
    // active -> completed, without the remaining steps.
    [[nodiscard]] core::Result<void> complete(const core::AssetId& id);
    // available or active -> failed or abandoned.
    [[nodiscard]] core::Result<void> fail(const core::AssetId& id);
    [[nodiscard]] core::Result<void> abandon(const core::AssetId& id);

    // Adds to a signal objective that is currently accepting progress.
    [[nodiscard]] core::Result<void> progress(const core::AssetId& id,
                                              const std::string& objective,
                                              std::uint64_t amount = 1);
    // Advances every matching objective of the owner's active quests.
    [[nodiscard]] core::Result<void> report(const core::AssetId& owner, const QuestSignal& signal);
    // Call after items, reputation or other checked state changes.
    void refresh(const core::AssetId& owner);
    // Completes the current step's objectives. A step waiting for a branch
    // stays current.
    [[nodiscard]] core::Result<void> complete_step(const core::AssetId& id);
    // Takes a choice branch of the completed current step.
    [[nodiscard]] core::Result<void> choose_branch(const core::AssetId& id,
                                                   const std::string& step);

    // Grants unclaimed rewards of a completed quest; returns the first failure.
    [[nodiscard]] core::Result<void> claim_rewards(const core::AssetId& id);

    // Appends a step to an available or active instance.
    [[nodiscard]] core::Result<void> add_step(const core::AssetId& id, core::QuestStep step);
    // Adds to a step that is not completed.
    [[nodiscard]] core::Result<void> add_objective(const core::AssetId& id,
                                                   const std::string& step,
                                                   core::QuestObjective objective);

    // Null if there is no such instance. Valid until load.
    [[nodiscard]] const QuestInstance* find(const core::AssetId& id) const noexcept;
    [[nodiscard]] std::vector<core::AssetId> quests(const core::AssetId& owner) const;
    // The definition with the instance's added content.
    [[nodiscard]] core::Result<core::QuestData> data(const core::AssetId& id) const;

    // Every instance as JSON.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces all instances with saved ones, granting and publishing nothing.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    using Instances = std::map<core::AssetId, QuestInstance>;

    [[nodiscard]] core::Result<core::QuestData> merged(const QuestInstance& instance) const;
    [[nodiscard]] core::Result<void> check_references(const core::QuestData& data) const;
    [[nodiscard]] bool met(const core::AssetId& owner,
                           const std::vector<core::QuestRequirement>& requirements) const;
    [[nodiscard]] bool has_quest(const core::AssetId& owner, const core::AssetId& definition_id,
                                 core::QuestStatus status) const;
    [[nodiscard]] core::Result<QuestInstance*> open(const core::AssetId& id);
    [[nodiscard]] core::Result<core::AssetId> create(QuestInstance instance);
    [[nodiscard]] core::Result<void> close(const core::AssetId& id, core::QuestStatus status);

    void set_status(QuestInstance& instance, core::QuestStatus status);
    void set_progress(QuestInstance& instance, const core::QuestObjective& objective,
                      std::uint64_t value);
    bool advance(QuestInstance& instance);
    void settle(const core::AssetId& owner);
    [[nodiscard]] core::Result<void> grant(const core::AssetId& id);
    void flush();

    const core::AssetRegistry& registry_;
    const IQuestContext& context_;
    const ReputationStore& reputation_;
    IDomainNotificationSink* sink_{};
    std::map<std::string, QuestRewardHandler> handlers_;
    Instances instances_;
    std::deque<core::AssetId> rewarding_;
    std::deque<DomainNotification> pending_;
    bool flushing_{};
    int granting_{};
};

// Who receives the built-in rewards. Either pointer may be null.
struct QuestRewardTarget {
    Character* character{}; // Items and statistics.
    Wallet* wallet{};       // Currency.
};

// Registers the item, currency, statistic and reputation handlers. The store
// must outlive the log.
void set_standard_reward_handlers(
    QuestLog& log, std::function<QuestRewardTarget(const core::AssetId& owner)> targets,
    ReputationStore& reputation);

} // namespace retroforge::engine
