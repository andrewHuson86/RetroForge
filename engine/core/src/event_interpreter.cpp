#include <retroforge/engine/event_interpreter.hpp>

#include "event_internal.hpp"

#include <algorithm>

namespace retroforge::engine {
namespace {

using core::Condition;
using core::ConditionType;
using core::EventValue;
using core::ValueType;
using detail::event_error;
using detail::event_reject;
using Done = core::Result<void>;

bool holds(const EventValue& value, ValueType type) {
    // The alternatives follow ValueType up to id.
    return value.index() == static_cast<std::size_t>(type);
}

bool in_range(std::int64_t value, const Condition& condition) {
    return (!condition.minimum || value >= *condition.minimum) &&
           (!condition.maximum || value <= *condition.maximum);
}

} // namespace

EventInterpreter::EventInterpreter(const core::AssetRegistry& registry,
                                   const IEventContext& context, ReputationStore& reputation,
                                   QuestLog& quests, EventLimits limits)
    : registry_(registry), context_(context), reputation_(reputation), quests_(quests),
      limits_(limits), schemas_(core::standard_action_schemas()) {
    add_builtins();
}

Done EventInterpreter::register_action(const std::string& type, core::ActionSchema schema,
                                       ActionHandler handler) {
    if (type.empty() || !handler) {
        return event_reject("event.action", "An action needs a type and a handler.");
    }
    if (schemas_.contains(type)) {
        return event_reject("event.action_exists", "The action is already defined.");
    }
    schemas_.emplace(type, std::move(schema));
    handlers_.emplace(type, std::move(handler));
    return Done::success();
}

Done EventInterpreter::set_handler(const std::string& type, ActionHandler handler) {
    // variable.set has no handler; it is part of the interpreter.
    if (!handler || !schemas_.contains(type) || handlers_.contains(type) ||
        type == "variable.set") {
        return event_reject("event.action_exists",
                            "The action is unknown or already has a handler.");
    }
    handlers_.emplace(type, std::move(handler));
    return Done::success();
}

core::Result<std::optional<ExecutionId>> EventInterpreter::start(EventRequest request) {
    return enqueue(std::move(request), depth_);
}

core::Result<std::optional<ExecutionId>> EventInterpreter::enqueue(EventRequest request,
                                                                   std::size_t depth) {
    using Started = core::Result<std::optional<ExecutionId>>;
    if (depth > limits_.max_chain_depth) {
        return Started::failure(event_error("event.depth_limit", "The event chain is too deep."));
    }

    Execution execution;
    execution.ref = request.event;
    execution.actor = request.actor;
    execution.payload = std::move(request.payload);
    execution.depth = depth;
    execution.owner.id = request.actor.is_null() ? request.event.id : request.actor;

    if (request.event.scope == core::DefinitionScope::runtime) {
        const auto found = std::find_if(
            runtime_.events.begin(), runtime_.events.end(),
            [&](const core::RuntimeEvent& event) { return event.id == request.event.id; });
        if (found == runtime_.events.end()) {
            return Started::failure(event_error("event.unknown", "There is no such event."));
        }
        execution.owner = found->owner;
        execution.data = std::make_shared<const core::EventData>(found->data);
    } else {
        const auto found = registry_.find(request.event.id);
        if (!found) return Started::failure(found.error());
        const auto asset = std::dynamic_pointer_cast<const core::EventDefinition>(found.value());
        if (!asset) {
            return Started::failure(event_error("event.unknown", "The asset is not an event."));
        }
        if (const auto valid = asset->validate(schemas_); !valid) {
            return Started::failure(valid.error());
        }
        if (const auto valid =
                core::check_event_references(asset->data(), schemas_, registry_, runtime_);
            !valid) {
            return Started::failure(valid.error());
        }
        execution.data = std::shared_ptr<const core::EventData>(asset, &asset->data());
    }

    if (execution.data->reentry == core::ReentryPolicy::skip) {
        for (const auto& [id, other] : executions_) {
            if (other.ref == execution.ref && !other.cancelled) {
                return Started::success(std::nullopt);
            }
        }
    }
    if (executions_.size() >= limits_.max_executions) {
        return Started::failure(event_error("event.queue_limit", "Too many events are waiting."));
    }
    for (const auto& [name, variable] : execution.data->variables) {
        execution.variables.emplace(name, variable.initial.value);
    }
    executions_.emplace(++last_id_, std::move(execution));
    return Started::success(last_id_);
}

void EventInterpreter::publish(const DomainNotification& notification) {
    if (notifications_.size() >= limits_.max_notifications) {
        ++dropped_;
        return;
    }
    notifications_.push_back({notification, depth_});
}

bool EventInterpreter::cancel(ExecutionId id) {
    const auto found = executions_.find(id);
    if (found == executions_.end() || found->second.cancelled) return false;
    found->second.cancelled = true;
    // The running one is finished by run once its action returns.
    if (&found->second != current_) finish(id, EventStatus::cancelled);
    return true;
}

void EventInterpreter::cancel_all() {
    notifications_.clear();
    std::vector<ExecutionId> ids;
    for (const auto& [id, execution] : executions_) ids.push_back(id);
    for (const auto id : ids) cancel(id);
}

Done EventInterpreter::update(std::chrono::milliseconds elapsed) {
    if (updating_) return event_reject("event.reentrant", "update is already running.");
    if (elapsed.count() < 0) return event_reject("event.time", "Time cannot go backwards.");
    updating_ = true;
    for (auto& [id, execution] : executions_) {
        execution.wait -= std::min(execution.wait, elapsed);
    }
    std::size_t actions = 0;
    ExecutionId after = 0;
    for (;;) {
        route();
        // An execution queued behind an earlier one can become free again.
        auto next = executions_.upper_bound(after);
        while (next != executions_.end() &&
               (next->second.wait.count() > 0 || blocked(next->first, next->second))) {
            ++next;
        }
        if (next == executions_.end() || actions >= limits_.max_actions) break;
        after = next->first;
        run(after, actions);
    }
    updating_ = false;
    return Done::success();
}

bool EventInterpreter::blocked(ExecutionId id, const Execution& execution) const {
    if (execution.begun || execution.data->reentry != core::ReentryPolicy::queue) return false;
    for (const auto& [other_id, other] : executions_) {
        if (other_id >= id) return false;
        if (other.ref == execution.ref) return true;
    }
    return false;
}

void EventInterpreter::route() {
    while (!notifications_.empty()) {
        const Pending pending = std::move(notifications_.front());
        notifications_.pop_front();
        if (!router_) continue;
        depth_ = pending.depth;
        for (auto& request : router_(pending.notification)) {
            const auto ref = request.event;
            const auto actor = request.actor;
            const auto rejected = std::move(request.rejected);
            const auto started = enqueue(std::move(request), pending.depth);
            if (rejected && (!started || !started.value())) rejected();
            if (!started && listener_) {
                listener_({0, ref, actor, EventStatus::failed, {}, started.error()});
            }
        }
        depth_ = 0;
    }
}

void EventInterpreter::finish(ExecutionId id, EventStatus status, std::optional<core::Error> error,
                              std::string action) {
    const auto found = executions_.find(id);
    if (found == executions_.end()) return;
    const EventReport report{id,     found->second.ref, found->second.actor,
                             status, std::move(action), std::move(error)};
    const auto depth = found->second.depth;
    executions_.erase(found);
    if (router_ && status == EventStatus::completed) {
        const auto previous = depth_;
        depth_ = depth + 1;
        publish(GameplayNotification{core::TriggerCategory::event_completed,
                                     report.actor,
                                     {{"event_id", report.event.id}}});
        depth_ = previous;
    }
    if (listener_) {
        const auto previous = depth_;
        depth_ = depth + 1;
        listener_(report);
        depth_ = previous;
    }
}

void EventInterpreter::run(ExecutionId id, std::size_t& actions) {
    // Only finish erases, and cancel leaves the running execution to us.
    Execution& execution = executions_.at(id);
    current_ = &execution;
    // What this execution causes is one level deeper.
    depth_ = execution.depth + 1;
    const core::EventData& data = *execution.data;

    EventStatus status = EventStatus::completed;
    std::optional<core::Error> error;
    std::string failed;
    bool waiting = false;

    if (!execution.begun) {
        execution.begun = true;
        if (data.condition) {
            const auto met = test(execution, *data.condition);
            if (!met) {
                status = EventStatus::failed;
                error = met.error();
            } else if (!met.value()) {
                status = EventStatus::skipped;
            }
        }
    }
    while (status == EventStatus::completed && !execution.cancelled &&
           execution.next < data.actions.size()) {
        const core::EventAction& action = data.actions[execution.next];
        if (action.delay_ms > 0 && !execution.delayed) {
            execution.delayed = true;
            constexpr std::uint64_t longest = std::chrono::milliseconds::max().count();
            execution.wait = std::chrono::milliseconds(
                static_cast<std::int64_t>(std::min(action.delay_ms, longest)));
        }
        if (execution.wait.count() > 0 || actions >= limits_.max_actions) {
            waiting = true;
            break;
        }
        ++actions;
        ++execution.next;
        execution.delayed = false;
        bool allowed = true;
        if (action.condition) {
            const auto met = test(execution, *action.condition);
            if (!met) {
                status = EventStatus::failed;
                error = met.error();
                failed = action.id;
                break;
            }
            allowed = met.value();
        }
        if (!allowed) continue;
        if (const auto done = perform(execution, action); !done) {
            status = EventStatus::failed;
            error = done.error();
            failed = action.id;
        }
    }

    current_ = nullptr;
    depth_ = 0;
    if (execution.cancelled) {
        finish(id, EventStatus::cancelled);
    } else if (!waiting) {
        finish(id, status, std::move(error), std::move(failed));
    }
}

core::Result<EventValue> EventInterpreter::resolve(const Execution& execution,
                                                   const core::Operand& operand) const {
    using Value = core::Result<EventValue>;
    std::optional<EventValue> value;
    const auto lookup = [&](const auto& values) {
        const auto found = values.find(operand.name);
        if (found != values.end()) value = found->second;
    };
    switch (operand.source) {
    case core::ValueSource::literal: return Value::success(operand.value);
    case core::ValueSource::variable: lookup(execution.variables); break;
    case core::ValueSource::payload: lookup(execution.payload); break;
    case core::ValueSource::game:
        value = context_.game_variable(execution.actor, operand.name);
        break;
    }
    if (!value || !holds(*value, operand.type)) {
        return Value::failure(
            event_error("event.value", "A value is missing or has another type."));
    }
    return Value::success(std::move(*value));
}

core::Result<bool> EventInterpreter::test(const Execution& execution,
                                          const Condition& condition) const {
    using Met = core::Result<bool>;
    if (condition.type <= ConditionType::none_of) {
        const bool any = condition.type != ConditionType::all;
        bool result = !any;
        for (const auto& child : condition.children) {
            const auto met = test(execution, child);
            if (!met) return met;
            if (met.value() == any) {
                result = any;
                break;
            }
        }
        return Met::success(condition.type == ConditionType::none_of ? !result : result);
    }

    core::AssetId subject = execution.actor;
    if (condition.subject) {
        const auto value = resolve(execution, *condition.subject);
        if (!value) return Met::failure(value.error());
        subject = std::get<core::AssetId>(value.value());
    }
    core::AssetId target{};
    if (condition.target) {
        const auto value = resolve(execution, *condition.target);
        if (!value) return Met::failure(value.error());
        target = std::get<core::AssetId>(value.value());
    }

    switch (condition.type) {
    case ConditionType::reputation:
        return reputation_.meets(
            subject, {target, condition.minimum, condition.maximum, condition.level});
    case ConditionType::quest_state:
    case ConditionType::step_state:
    case ConditionType::objective_state: {
        std::vector<core::AssetId> candidates;
        if (condition.instance) {
            candidates.push_back(target);
        } else {
            candidates = quests_.quests(subject);
        }
        for (const auto& id : candidates) {
            const QuestInstance* quest = quests_.find(id);
            if (!quest || quest->owner_id != subject ||
                (!condition.instance && quest->definition_id != target)) {
                continue;
            }
            if (condition.type == ConditionType::quest_state) {
                if (quest->status == condition.status) return Met::success(true);
                continue;
            }
            const bool completed = condition.progress == core::ProgressState::completed;
            const bool active = quest->status == core::QuestStatus::active;
            if (condition.type == ConditionType::step_state) {
                const bool done = std::find(quest->completed_steps.begin(),
                                            quest->completed_steps.end(), condition.key) !=
                                  quest->completed_steps.end();
                if (completed ? done : active && !done && quest->current_step == condition.key) {
                    return Met::success(true);
                }
                continue;
            }
            const auto data = quests_.data(id);
            if (!data) return Met::failure(data.error());
            const auto finished = [&](const core::QuestObjective& objective) {
                const auto found = quest->progress.find(objective.id);
                return found != quest->progress.end() && found->second >= objective.count;
            };
            for (const auto& step : data.value().steps) {
                for (const auto& objective : step.objectives) {
                    const bool current = active && step.id == quest->current_step;
                    if (objective.id == condition.key &&
                        (completed ? finished(objective) : current && !finished(objective))) {
                        return Met::success(true);
                    }
                    // In a sequential step, nothing later is active yet.
                    if (!completed && current && step.sequential && !finished(objective)) break;
                }
            }
        }
        return Met::success(false);
    }
    case ConditionType::inventory: {
        const auto held = context_.item_count(subject, target);
        return Met::success(
            (!condition.minimum || held >= static_cast<std::uint64_t>(*condition.minimum)) &&
            (!condition.maximum || held <= static_cast<std::uint64_t>(*condition.maximum)));
    }
    case ConditionType::statistic: {
        const auto value = context_.statistic(subject, condition.key);
        return Met::success(value && in_range(*value, condition));
    }
    case ConditionType::world:
        return Met::success(context_.world_flag(subject, condition.key));
    case ConditionType::compare: {
        const auto left = resolve(execution, *condition.left);
        if (!left) return Met::failure(left.error());
        const auto right = resolve(execution, *condition.right);
        if (!right) return Met::failure(right.error());
        const EventValue& a = left.value();
        const EventValue& b = right.value();
        if (condition.comparison == core::Comparison::equal) return Met::success(a == b);
        if (condition.comparison == core::Comparison::not_equal) return Met::success(a != b);
        // Validation allows ordering only for integers and numbers.
        const auto ordered = [&condition](const auto& x, const auto& y) {
            switch (condition.comparison) {
            case core::Comparison::less: return x < y;
            case core::Comparison::less_equal: return x <= y;
            case core::Comparison::greater: return x > y;
            default: return x >= y;
            }
        };
        if (const auto* number = std::get_if<std::int64_t>(&a)) {
            return Met::success(ordered(*number, std::get<std::int64_t>(b)));
        }
        return Met::success(ordered(std::get<double>(a), std::get<double>(b)));
    }
    default: break;
    }
    return Met::failure(event_error("event.condition", "The condition is unknown."));
}

Done EventInterpreter::perform(Execution& execution, const core::EventAction& action) {
    ActionCall call;
    call.actor = execution.actor;
    for (const auto& [name, operand] : action.parameters) {
        auto value = resolve(execution, operand);
        if (!value) return Done::failure(value.error());
        call.parameters.emplace(name, std::move(value.value()));
    }
    if (action.type == "variable.set") {
        execution.variables[detail::argument<std::string>(call, "name")] =
            call.parameters.at("value");
        return Done::success();
    }
    const auto found = handlers_.find(action.type);
    if (found == handlers_.end()) {
        return event_reject("event.no_handler", "No handler performs this action.");
    }
    const ActionResult result = found->second(call);
    if (!result) return Done::failure(result.error());
    // The action may have changed state that quest objectives are checked from.
    if (!call.actor.is_null()) quests_.refresh(call.actor);
    if (!action.store.empty()) {
        const auto type = execution.data->variables.at(action.store).initial.type;
        if (!result.value() || !holds(*result.value(), type)) {
            return event_reject("event.value", "The action returned no storable value.");
        }
        execution.variables[action.store] = *result.value();
    }
    return Done::success();
}

core::Result<bool> EventInterpreter::check(const core::Condition& condition,
                                           const core::AssetId& actor,
                                           const EventPayload& payload) const {
    Execution execution;
    execution.actor = actor;
    execution.payload = payload;
    return test(execution, condition);
}

Done EventInterpreter::load_runtime_definitions(core::RuntimeDefinitions data) {
    if (updating_) return event_reject("event.reentrant", "Cannot load during update.");
    if (const auto valid = core::validate_runtime_definitions(data, schemas_, registry_); !valid) {
        return valid;
    }
    cancel_all();
    runtime_ = std::move(data);
    trigger_overrides_.clear();
    return Done::success();
}

std::optional<bool> EventInterpreter::trigger_override(const core::AssetId& id) const {
    const auto found = trigger_overrides_.find(id);
    if (found == trigger_overrides_.end()) return std::nullopt;
    return found->second;
}

} // namespace retroforge::engine
