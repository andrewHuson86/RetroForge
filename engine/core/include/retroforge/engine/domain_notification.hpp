#pragma once

#include <retroforge/core/event_definition.hpp>
#include <retroforge/core/identifiers.hpp>
#include <retroforge/core/quest_definition.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <variant>

namespace retroforge::engine {

// One reputation value before and after a change, with its level IDs.
struct ReputationChange {
    core::AssetId actor_id{};
    core::AssetId target_id{};
    std::int64_t before{};
    std::int64_t after{};
    std::string before_level;
    std::string after_level;
};

struct ReputationValueChanged {
    ReputationChange change;
};

struct ReputationLevelChanged {
    ReputationChange change;
};

// A threshold is the minimum of a level above the first. Rising means the value
// went from below it to it or above; falling is the reverse.
struct ReputationThresholdCrossed {
    ReputationChange change;
    std::int64_t threshold{};
    std::string level; // The level that starts at the threshold.
    bool rising{};
};

// The quest a notification is about, with its status before and after.
struct QuestRef {
    core::AssetId instance_id{};
    core::AssetId definition_id{}; // Null for a runtime-created quest.
    core::AssetId owner_id{};
    core::QuestStatus before{};
    core::QuestStatus after{};
};

struct QuestAvailable {
    QuestRef quest;
};
struct QuestActivated {
    QuestRef quest;
};
struct QuestProgressed {
    QuestRef quest;
    std::string step_id;
    std::string objective_id;
    std::uint64_t before{};
    std::uint64_t after{};
};
struct QuestObjectiveCompleted {
    QuestRef quest;
    std::string step_id;
    std::string objective_id;
};
struct QuestStepCompleted {
    QuestRef quest;
    std::string step_id;
};
struct QuestCompleted {
    QuestRef quest;
};
struct QuestFailed {
    QuestRef quest;
};
struct QuestAbandoned {
    QuestRef quest;
};

// Something that happened in any other system: areas, interactions, containers,
// items, entities, locations, timers, dialogue, events, the game, maps and
// variables. fields holds the category's payload fields other than "actor_id";
// see core::payload_field. Reputation and quest changes use the types above.
struct GameplayNotification {
    core::TriggerCategory category{core::TriggerCategory::game_started};
    core::AssetId actor_id{}; // Null if nobody did it.
    std::map<std::string, core::EventValue> fields;
};

using DomainNotification =
    std::variant<ReputationValueChanged, ReputationLevelChanged, ReputationThresholdCrossed,
                 QuestAvailable, QuestActivated, QuestProgressed, QuestObjectiveCompleted,
                 QuestStepCompleted, QuestCompleted, QuestFailed, QuestAbandoned,
                 GameplayNotification>;

// Receives notifications from gameplay systems.
class IDomainNotificationSink {
public:
    virtual ~IDomainNotificationSink() = default;
    // It must not throw or destroy the publisher.
    virtual void publish(const DomainNotification& notification) = 0;
};

} // namespace retroforge::engine
