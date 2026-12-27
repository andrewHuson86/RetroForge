#pragma once

#include <retroforge/core/identifiers.hpp>

#include <cstdint>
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

using DomainNotification =
    std::variant<ReputationValueChanged, ReputationLevelChanged, ReputationThresholdCrossed>;

// Receives notifications from gameplay systems.
class IDomainNotificationSink {
public:
    virtual ~IDomainNotificationSink() = default;
    // It must not throw or destroy the publisher.
    virtual void publish(const DomainNotification& notification) = 0;
};

} // namespace retroforge::engine
