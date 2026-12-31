#pragma once

#include <retroforge/core/event_definition.hpp>
#include <retroforge/engine/quest.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace retroforge::engine {

// What events need to know about the game.
class IEventContext : public IQuestContext {
public:
    // Empty if there is no such game variable.
    [[nodiscard]] virtual std::optional<core::EventValue> game_variable(
        const core::AssetId& actor, const std::string& name) const = 0;
};

// Fields of the notification that started an event.
using EventPayload = std::map<std::string, core::EventValue>;

struct EventRequest {
    core::EventRef event;
    core::AssetId actor{};
    EventPayload payload;
    // Called by the router's caller if the request queued no execution.
    std::function<void()> rejected{};
};

using ExecutionId = std::uint64_t;

// skipped: the event's condition was false.
enum class EventStatus : std::uint8_t { completed, skipped, cancelled, failed };

struct EventReport {
    ExecutionId execution{}; // Zero if a routed request could not be queued.
    core::EventRef event;
    core::AssetId actor{};
    EventStatus status{EventStatus::completed};
    std::string action; // The action that failed.
    std::optional<core::Error> error;
};

// One action with its parameters resolved to values.
struct ActionCall {
    core::AssetId actor{};
    std::map<std::string, core::EventValue> parameters;
};

// The value is what "store" receives; empty for an action without a result.
// A handler must succeed completely or change nothing, and must not throw.
using ActionResult = core::Result<std::optional<core::EventValue>>;
using ActionHandler = std::function<ActionResult(const ActionCall&)>;

struct EventLimits {
    std::size_t max_executions{256};     // Queued, delayed and running.
    std::size_t max_notifications{1024}; // Waiting to be routed.
    std::size_t max_chain_depth{16};     // Events started because of events.
    std::size_t max_actions{1024};       // Per update; the rest waits.
};

// Runs events. Nothing executes inside start or publish: update does the work,
// one execution at a time in the order they were started, each until it ends or
// reaches a delay. A failed action ends its execution; earlier actions stay.
//
// The quest, reputation, runtime definition, variable, event and trigger
// actions are built in. Other actions need a handler. The registry, context,
// reputation store and quest log must outlive the interpreter. To receive
// notifications, set it as their sink. Executions and notifications are not
// saved. Not thread safe.
class EventInterpreter final : public IDomainNotificationSink {
public:
    // Chooses the events a notification starts.
    using Router = std::function<std::vector<EventRequest>(const DomainNotification&)>;
    // Told how each execution ended. It may call start and cancel.
    using Listener = std::function<void(const EventReport&)>;

    EventInterpreter(const core::AssetRegistry& registry, const IEventContext& context,
                     ReputationStore& reputation, QuestLog& quests, EventLimits limits = {});
    EventInterpreter(const EventInterpreter&) = delete;
    EventInterpreter& operator=(const EventInterpreter&) = delete;

    // Adds a game action, or gives a standard action its handler. A built-in
    // action cannot be replaced, and a standard action keeps its schema.
    [[nodiscard]] core::Result<void> register_action(const std::string& type,
                                                     core::ActionSchema schema,
                                                     ActionHandler handler);
    // As above, for an action of standard_action_schemas.
    [[nodiscard]] core::Result<void> set_handler(const std::string& type, ActionHandler handler);
    [[nodiscard]] const core::ActionSchemas& schemas() const noexcept { return schemas_; }

    void set_router(Router router) { router_ = std::move(router); }
    void set_listener(Listener listener) { listener_ = std::move(listener); }

    // Queues the event. Empty if its "skip" policy dropped it.
    [[nodiscard]] core::Result<std::optional<ExecutionId>> start(EventRequest request);
    void publish(const DomainNotification& notification) override;

    // Whether a condition without event variables holds now.
    [[nodiscard]] core::Result<bool> check(const core::Condition& condition,
                                           const core::AssetId& actor,
                                           const EventPayload& payload) const;

    // Adds a runtime trigger. It needs an owner and an unused ID.
    [[nodiscard]] core::Result<void> add_runtime_trigger(core::RuntimeTrigger trigger);
    // False if there is no such runtime trigger.
    bool remove_runtime_trigger(const core::AssetId& id);
    // A runtime trigger or a trigger asset.
    [[nodiscard]] core::Result<void> set_trigger_enabled(const core::AssetId& id, bool enabled);
    [[nodiscard]] const std::map<core::AssetId, bool>& trigger_overrides() const noexcept {
        return trigger_overrides_;
    }

    // Advances delays by elapsed, then routes notifications and runs ready
    // executions. Fails if called from a handler, router or listener.
    [[nodiscard]] core::Result<void> update(std::chrono::milliseconds elapsed);

    // Actions already run stay. False if there is no such execution.
    bool cancel(ExecutionId id);
    void cancel_all(); // Also drops waiting notifications.

    [[nodiscard]] std::size_t execution_count() const noexcept { return executions_.size(); }
    // No execution or notification is waiting, so saving now loses no event work.
    [[nodiscard]] bool idle() const noexcept {
        return executions_.empty() && notifications_.empty();
    }
    [[nodiscard]] bool updating() const noexcept { return updating_; }
    // Notifications dropped because the queue was full.
    [[nodiscard]] std::size_t dropped_notifications() const noexcept { return dropped_; }

    [[nodiscard]] const core::RuntimeDefinitions& runtime_definitions() const noexcept {
        return runtime_;
    }
    // Replaces them, cancelling everything. Fails during update.
    [[nodiscard]] core::Result<void> load_runtime_definitions(core::RuntimeDefinitions data);
    // What trigger.enable or trigger.disable last set for a trigger asset.
    [[nodiscard]] std::optional<bool> trigger_override(const core::AssetId& id) const;

private:
    struct Execution {
        core::EventRef ref;
        core::AssetId actor{};
        core::RuntimeOwner owner; // For definitions it creates.
        std::shared_ptr<const core::EventData> data; // Kept if the event is removed.
        EventPayload payload;
        std::map<std::string, core::EventValue> variables;
        std::size_t depth{};
        std::size_t next{};
        std::chrono::milliseconds wait{};
        bool begun{};
        bool delayed{}; // The next action's delay has started.
        bool cancelled{};
    };
    struct Pending {
        DomainNotification notification;
        std::size_t depth{};
    };

    [[nodiscard]] core::Result<std::optional<ExecutionId>> enqueue(EventRequest request,
                                                                   std::size_t depth);
    [[nodiscard]] bool blocked(ExecutionId id, const Execution& execution) const;
    void route();
    void run(ExecutionId id, std::size_t& actions);
    void finish(ExecutionId id, EventStatus status, std::optional<core::Error> error = {},
                std::string action = {});

    [[nodiscard]] core::Result<core::EventValue> resolve(const Execution& execution,
                                                         const core::Operand& operand) const;
    [[nodiscard]] core::Result<bool> test(const Execution& execution,
                                          const core::Condition& condition) const;
    [[nodiscard]] core::Result<void> perform(Execution& execution,
                                             const core::EventAction& action);
    void add_builtins();

    const core::AssetRegistry& registry_;
    const IEventContext& context_;
    ReputationStore& reputation_;
    QuestLog& quests_;
    EventLimits limits_;
    core::ActionSchemas schemas_;
    std::map<std::string, ActionHandler> handlers_;
    Router router_;
    Listener listener_;
    std::map<ExecutionId, Execution> executions_; // ID order is queue order.
    std::deque<Pending> notifications_;
    core::RuntimeDefinitions runtime_;
    std::map<core::AssetId, bool> trigger_overrides_;
    ExecutionId last_id_{};
    std::size_t dropped_{};
    // The execution now calling out, read by the built-ins and publish.
    const Execution* current_{};
    std::size_t depth_{}; // Depth of work started by what is happening now.
    bool updating_{};
};

// Gives item.give, item.remove, inventory.set_limits, statistic.change and
// movement.set handlers that act on the actor's character.
void set_character_action_handlers(
    EventInterpreter& events, std::function<Character*(const core::AssetId& actor)> characters);

} // namespace retroforge::engine
