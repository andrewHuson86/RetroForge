#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/skill_definition.hpp>
#include <retroforge/engine/domain_notification.hpp>
#include <retroforge/engine/event_interpreter.hpp>
#include <retroforge/engine/progression.hpp>
#include <retroforge/engine/quest.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace retroforge::engine {

// What one character has learned.
struct SkillState {
    // Node ranks by tree ID and node ID.
    std::map<core::AssetId, std::map<std::string, std::uint32_t>> ranks;
    std::set<core::AssetId> granted; // Abilities learned outside skill trees.
};

// Answers a node's condition. It must not throw.
using SkillConditionHandler =
    std::function<bool(const core::AssetId& character, const std::string& condition)>;

// Learned skills and abilities of the characters in one playthrough, by
// character instance ID. All learning is permanent. A failed operation changes
// nothing. Notifications are published after the change. The sink and condition
// handler may call back into the store. The registry, progression store and sink
// must outlive the store. Not thread safe.
class SkillStore {
public:
    SkillStore(const core::AssetRegistry& registry, ProgressionStore& progression)
        : registry_(registry), progression_(progression) {}
    SkillStore(const SkillStore&) = delete;
    SkillStore& operator=(const SkillStore&) = delete;

    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }
    // Without a handler, no condition is met.
    void set_condition_handler(SkillConditionHandler handler) { condition_ = std::move(handler); }

    // Success if the next rank of the node could be learned now.
    [[nodiscard]] core::Result<void> can_learn_node(const core::AssetId& character,
                                                    const core::AssetId& tree,
                                                    const std::string& node) const;
    // Learns the next rank and spends its skill points.
    [[nodiscard]] core::Result<void> learn_node(const core::AssetId& character,
                                                const core::AssetId& tree,
                                                const std::string& node);
    // Learns an ability directly, as a quest, reward or event does. Learning it
    // again succeeds and publishes nothing.
    [[nodiscard]] core::Result<void> grant_ability(const core::AssetId& character,
                                                   const core::AssetId& ability);

    [[nodiscard]] std::uint32_t rank(const core::AssetId& character, const core::AssetId& tree,
                                     const std::string& node) const noexcept;
    // Granted directly or by a learned node.
    [[nodiscard]] bool has_ability(const core::AssetId& character,
                                   const core::AssetId& ability) const;

    // Every character as JSON. Save it with the progression document.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces all state with saved state, publishing and spending nothing.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    void flush();

    const core::AssetRegistry& registry_;
    ProgressionStore& progression_;
    IDomainNotificationSink* sink_{};
    SkillConditionHandler condition_;
    std::map<core::AssetId, SkillState> states_;
    std::deque<DomainNotification> pending_;
    bool flushing_{};
};

// Level rewards, quest rewards and the "ability.grant" action of type "ability"
// grant the target ability. The skill store must outlive the others.
void set_ability_reward_handler(ProgressionStore& progression, SkillStore& skills);
void set_ability_reward_handler(QuestLog& log, SkillStore& skills);
void set_skill_action_handlers(EventInterpreter& events, SkillStore& skills);

} // namespace retroforge::engine
