#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/reputation_definition.hpp>
#include <retroforge/engine/domain_notification.hpp>

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace retroforge::engine {

// Everything set must hold. At least one condition is needed.
struct ReputationRequirement {
    core::AssetId target_id{};
    std::optional<std::int64_t> minimum;
    std::optional<std::int64_t> maximum;
    std::optional<std::string> level; // The current level ID must equal this.
};

// The reputation of actors with targets in one playthrough. An actor is any
// non-null ID chosen by the game, such as a character instance ID. A pair that
// was never changed has the definition's default. Changes clamp to the bounds;
// a failed operation changes nothing.
//
// Notifications are published after the change, in order: value, level, then
// each threshold in the direction of travel. A change made by the sink is
// applied at once; its notifications follow those already waiting. The sink
// must stop such chains itself. The registry and sink must outlive the store.
// Not thread safe.
class ReputationStore {
public:
    explicit ReputationStore(const core::AssetRegistry& registry) : registry_(registry) {}
    ReputationStore(const ReputationStore&) = delete;
    ReputationStore& operator=(const ReputationStore&) = delete;

    // Null removes the sink.
    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }

    [[nodiscard]] core::Result<std::int64_t> value(const core::AssetId& actor_id,
                                                   const core::AssetId& target_id) const;
    [[nodiscard]] core::Result<std::string> level(const core::AssetId& actor_id,
                                                  const core::AssetId& target_id) const;
    [[nodiscard]] core::Result<bool> meets(const core::AssetId& actor_id,
                                           const ReputationRequirement& requirement) const;

    [[nodiscard]] core::Result<void> set(const core::AssetId& actor_id,
                                         const core::AssetId& target_id, std::int64_t value);
    [[nodiscard]] core::Result<void> increase(const core::AssetId& actor_id,
                                              const core::AssetId& target_id,
                                              std::uint64_t amount);
    [[nodiscard]] core::Result<void> decrease(const core::AssetId& actor_id,
                                              const core::AssetId& target_id,
                                              std::uint64_t amount);
    // Forgets the stored value, returning the pair to the default.
    [[nodiscard]] core::Result<void> reset(const core::AssetId& actor_id,
                                           const core::AssetId& target_id);

    // The stored values as JSON.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces all values with saved ones, publishing nothing.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    using Key = std::pair<core::AssetId, core::AssetId>; // Actor, target.
    using Values = std::map<Key, std::int64_t>;

    struct Current {
        std::shared_ptr<const core::ReputationDefinition> definition;
        std::int64_t value{};
    };

    [[nodiscard]] core::Result<Current> current(const core::AssetId& actor_id,
                                                const core::AssetId& target_id) const;
    void announce(const Key& key, const core::ReputationDefinition& definition,
                  std::int64_t before, std::int64_t after);

    const core::AssetRegistry& registry_;
    Values values_;
    IDomainNotificationSink* sink_{};
    std::deque<DomainNotification> pending_;
    bool publishing_{};
};

} // namespace retroforge::engine
