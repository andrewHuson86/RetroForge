#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/effect_definition.hpp>
#include <retroforge/engine/character.hpp>
#include <retroforge/engine/domain_notification.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace retroforge::engine {

// One timed or periodic effect on one target.
struct ActiveEffect {
    core::AssetId effect_id{};
    core::AssetId source_id{}; // Who applied it last; may be null.
    std::uint32_t stacks{1};
    std::uint32_t remaining_ms{}; // 0 if it lasts until removed.
    std::uint32_t next_tick_ms{}; // 0 if it is not periodic.
    std::uint64_t sequence{};     // Order of application.
};

// Carries out an action. amount is already multiplied by the stacks. It must not
// throw, and may call back into the store.
using EffectActionHandler = std::function<core::Result<void>(
    const core::AssetId& target, const std::string& name, std::int64_t amount)>;

// Active effects of the targets in one playthrough, by instance ID. A target has
// at most one instance of an effect. It holds no learned abilities.
//
// An operation changes the effects first, then delivers its actions and
// notifications in order. Operations made by a handler or sink change the
// effects at once; their deliveries follow those already waiting, and their
// results do not report action failures (the outer operation does). A chain of
// applications caused by deliveries stops at max_chain.
//
// The registry and sink must outlive the store. Not thread safe.
class EffectStore {
public:
    static constexpr std::uint32_t max_chain = 8;
    static constexpr std::uint32_t max_update_ms = 60'000;

    explicit EffectStore(const core::AssetRegistry& registry) : registry_(registry) {}
    EffectStore(const EffectStore&) = delete;
    EffectStore& operator=(const EffectStore&) = delete;

    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }
    void set_handler(std::string type, EffectActionHandler handler) {
        handlers_[std::move(type)] = std::move(handler);
    }

    // Fails without a change if the effect is unusable or an action type has no
    // handler. A failing handler is reported, but the effect stays applied.
    [[nodiscard]] core::Result<void> apply(const core::AssetId& target,
                                           const core::AssetId& effect,
                                           const core::AssetId& source = {});
    // Success if apply would accept the effect now. Changes nothing.
    [[nodiscard]] core::Result<void> can_apply(const core::AssetId& target,
                                               const core::AssetId& effect) const;
    // Removes one effect, dispellable or not.
    [[nodiscard]] core::Result<void> remove(const core::AssetId& target,
                                            const core::AssetId& effect);
    // Removes the dispellable effects of a polarity; returns how many.
    [[nodiscard]] core::Result<std::size_t> dispel(const core::AssetId& target,
                                                   core::EffectPolarity polarity);
    [[nodiscard]] core::Result<std::size_t> remove_all(const core::AssetId& target);

    // Advances time. Events happen in time order, then by target ID and order of
    // application; a tick comes before an expiry at the same time. The result
    // does not depend on how the time is split into calls. Fails if called from
    // a handler or sink, or with more than max_update_ms. An action failure is
    // returned after all the time has passed.
    [[nodiscard]] core::Result<void> update(std::uint32_t delta_ms);

    // In order of application.
    [[nodiscard]] std::vector<ActiveEffect> active(const core::AssetId& target) const;
    // The sum of the active effects' statistic modifiers.
    [[nodiscard]] core::EquipmentStats modifiers(const core::AssetId& target) const;

    // Both fail while deliveries are running.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces all effects, running and publishing nothing.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    struct Instance {
        std::shared_ptr<const core::EffectDefinition> definition;
        ActiveEffect state;
    };
    struct Delivery {
        std::uint32_t depth{};
        std::function<void()> run;
    };

    [[nodiscard]] Instance* find(const core::AssetId& target, const core::AssetId& effect);
    void queue(std::function<void()> run);
    void publish(DomainNotification notification);
    void run_actions(const core::AssetId& target, const core::EffectDefinition& definition,
                     core::EffectPhase phase, std::uint32_t stacks);
    void end(const core::AssetId& target, const core::AssetId& effect, EffectEnd reason);
    [[nodiscard]] core::Result<void> drain();

    const core::AssetRegistry& registry_;
    IDomainNotificationSink* sink_{};
    std::map<std::string, EffectActionHandler> handlers_;
    std::map<core::AssetId, std::vector<Instance>> targets_; // In application order.
    std::uint64_t next_sequence_{1};
    std::deque<Delivery> pending_;
    std::optional<core::Error> failure_;
    std::uint32_t depth_{};
    bool draining_{};
    bool updating_{};
};

// Registers the "health" action type, which changes a character's health within
// 0 and its maximum. find returns null for an unknown target.
void set_health_effect_handler(EffectStore& effects,
                               std::function<Character*(const core::AssetId&)> find);

} // namespace retroforge::engine
