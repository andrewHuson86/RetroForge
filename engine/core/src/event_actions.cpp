#include <retroforge/engine/event_interpreter.hpp>

#include "event_internal.hpp"

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/movement_capability.hpp>

#include <algorithm>
#include <limits>

namespace retroforge::engine {
namespace {

using core::AssetId;
using core::Document;
using core::EventValue;
using detail::argument;
using detail::bad_parameter;
using detail::event_error;
using detail::event_reject;
using detail::no_value;
using Done = core::Result<void>;

ActionResult created(const core::Result<AssetId>& id) {
    return id ? ActionResult::success(EventValue(id.value())) : ActionResult::failure(id.error());
}

template <typename List> auto find_by_id(List& list, const AssetId& id) {
    return std::find_if(list.begin(), list.end(),
                        [&](const auto& entry) { return entry.id == id; });
}

bool fits_u32(std::int64_t value) {
    return value >= 0 && value <= std::numeric_limits<std::uint32_t>::max();
}

} // namespace

void EventInterpreter::add_builtins() {
    const auto id_of = [](const ActionCall& call, const char* name) {
        return argument<AssetId>(call, name);
    };

    handlers_["reputation.change"] = [this, id_of](const ActionCall& call) {
        const auto amount = argument<std::int64_t>(call, "amount");
        const auto target = id_of(call, "target");
        // Negated as unsigned, so the lowest value does not overflow.
        return no_value(
            amount >= 0
                ? reputation_.increase(call.actor, target, static_cast<std::uint64_t>(amount))
                : reputation_.decrease(call.actor, target,
                                       0U - static_cast<std::uint64_t>(amount)));
    };

    handlers_["quest.offer"] = [this, id_of](const ActionCall& call) {
        return created(quests_.offer(call.actor, id_of(call, "quest")));
    };
    // Captures the log itself: with "this" here, GCC 13's UBSan reports the call.
    const auto on_quest = [&quests = quests_, id_of](Done (QuestLog::*operation)(const AssetId&)) {
        return [&quests, id_of, operation](const ActionCall& call) {
            return no_value((quests.*operation)(id_of(call, "instance")));
        };
    };
    handlers_["quest.activate"] = on_quest(&QuestLog::activate);
    handlers_["quest.complete"] = on_quest(&QuestLog::complete);
    handlers_["quest.fail"] = on_quest(&QuestLog::fail);
    handlers_["quest.abandon"] = on_quest(&QuestLog::abandon);
    handlers_["quest.claim_rewards"] = on_quest(&QuestLog::claim_rewards);
    handlers_["quest.progress"] = [this, id_of](const ActionCall& call) {
        std::int64_t amount = 1;
        if (call.parameters.contains("amount")) {
            amount = argument<std::int64_t>(call, "amount");
        }
        if (amount <= 0) return bad_parameter();
        return no_value(quests_.progress(id_of(call, "instance"),
                                         argument<std::string>(call, "objective"),
                                         static_cast<std::uint64_t>(amount)));
    };
    handlers_["quest.report"] = [this](const ActionCall& call) {
        // The signal objective types of core::QuestObjectiveType.
        using Type = core::QuestObjectiveType;
        const std::map<std::string, Type> types{{"entity_defeat", Type::entity_defeat},
                                                {"interaction", Type::interaction},
                                                {"dialogue", Type::dialogue},
                                                {"location", Type::location},
                                                {"container", Type::container}};
        const auto type = types.find(argument<std::string>(call, "type"));
        if (type == types.end()) return bad_parameter();
        QuestSignal signal;
        signal.type = type->second;
        if (call.parameters.contains("target")) {
            signal.target = argument<AssetId>(call, "target");
        }
        if (call.parameters.contains("key")) signal.key = argument<std::string>(call, "key");
        if (call.parameters.contains("count")) {
            const auto count = argument<std::int64_t>(call, "count");
            if (count <= 0) return bad_parameter();
            signal.count = static_cast<std::uint64_t>(count);
        }
        if (call.parameters.contains("delivery")) {
            signal.delivery_id = argument<AssetId>(call, "delivery");
        }
        return no_value(quests_.report(call.actor, signal));
    };
    handlers_["quest.create"] = [this](const ActionCall& call) {
        auto data = core::parse_quest_data(argument<Document>(call, "quest").json);
        if (!data) return ActionResult::failure(data.error());
        return created(quests_.create_runtime(call.actor, std::move(data.value())));
    };
    handlers_["quest.add_step"] = [this, id_of](const ActionCall& call) {
        auto data = core::parse_quest_data("{\"steps\":[" + argument<Document>(call, "step").json + "]}");
        if (!data) return ActionResult::failure(data.error());
        if (data.value().steps.size() != 1) return bad_parameter();
        return no_value(
            quests_.add_step(id_of(call, "instance"), std::move(data.value().steps.front())));
    };
    handlers_["quest.add_objective"] = [this, id_of](const ActionCall& call) {
        auto data = core::parse_quest_data("{\"steps\":[{\"id\":\"step\",\"objectives\":[" +
                                argument<Document>(call, "objective").json + "]}]}");
        if (!data) return ActionResult::failure(data.error());
        if (data.value().steps.size() != 1 || data.value().steps[0].objectives.size() != 1) {
            return bad_parameter();
        }
        return no_value(quests_.add_objective(
            id_of(call, "instance"), argument<std::string>(call, "step"),
            std::move(data.value().steps.front().objectives.front())));
    };

    // Runtime definitions change only if the whole set stays valid.
    const auto commit = [this](core::RuntimeDefinitions next) -> Done {
        const auto valid = core::validate_runtime_definitions(next, schemas_, registry_);
        if (valid) runtime_ = std::move(next);
        return valid;
    };
    const auto add = [commit](auto entry, auto member, core::RuntimeDefinitions next) {
        const auto id = AssetId::generate();
        if (!id) return ActionResult::failure(id.error());
        entry.id = id.value();
        (next.*member).push_back(std::move(entry));
        if (const auto valid = commit(std::move(next)); !valid) {
            return ActionResult::failure(valid.error());
        }
        return ActionResult::success(EventValue(id.value()));
    };

    handlers_["event.create"] = [this, add](const ActionCall& call) {
        auto data = core::parse_event_data(argument<Document>(call, "event").json);
        if (!data) return ActionResult::failure(data.error());
        return add(core::RuntimeEvent{{}, current_->owner, true, std::move(data.value())},
                   &core::RuntimeDefinitions::events, runtime_);
    };
    handlers_["event.remove"] = [this, commit, id_of](const ActionCall& call) {
        auto next = runtime_;
        const auto found = find_by_id(next.events, id_of(call, "event"));
        if (found == next.events.end()) {
            return no_value(event_reject("event.unknown", "There is no such runtime event."));
        }
        next.events.erase(found);
        // Fails while a trigger still names the event.
        return no_value(commit(std::move(next)));
    };
    handlers_["event.start"] = [this, id_of](const ActionCall& call) {
        const bool runtime =
            call.parameters.contains("runtime") && argument<bool>(call, "runtime");
        const core::EventRef ref{
            runtime ? core::DefinitionScope::runtime : core::DefinitionScope::asset,
            id_of(call, "event")};
        // The child shares the actor and payload, and runs after this one.
        const auto started =
            enqueue({ref, call.actor, current_->payload}, current_->depth + 1);
        return started ? ActionResult::success(std::nullopt)
                       : ActionResult::failure(started.error());
    };

    // The optional "event" replaces the document's target with a runtime event,
    // whose ID a document cannot know in advance. "owner" and "step" tie the
    // trigger to a quest instance or step.
    handlers_["trigger.create"] = [this, id_of](const ActionCall& call) {
        auto data = core::parse_trigger_data(argument<Document>(call, "trigger").json);
        if (!data) return ActionResult::failure(data.error());
        if (call.parameters.contains("event")) {
            data.value().event = {core::DefinitionScope::runtime, id_of(call, "event")};
        }
        core::RuntimeOwner owner = current_->owner;
        if (call.parameters.contains("owner")) owner = {id_of(call, "owner"), {}};
        if (call.parameters.contains("step")) {
            owner.step = argument<std::string>(call, "step");
        }
        const auto id = AssetId::generate();
        if (!id) return ActionResult::failure(id.error());
        const auto added =
            add_runtime_trigger({id.value(), std::move(owner), std::move(data.value())});
        return added ? ActionResult::success(EventValue(id.value()))
                     : ActionResult::failure(added.error());
    };
    const auto set_enabled = [this, id_of](bool enabled) {
        return [this, id_of, enabled](const ActionCall& call) {
            return no_value(set_trigger_enabled(id_of(call, "trigger"), enabled));
        };
    };
    handlers_["trigger.enable"] = set_enabled(true);
    handlers_["trigger.disable"] = set_enabled(false);
    handlers_["trigger.remove"] = [this, id_of](const ActionCall& call) {
        if (!remove_runtime_trigger(id_of(call, "trigger"))) {
            return no_value(
                event_reject("event.unknown_trigger", "Only runtime triggers can be removed."));
        }
        return no_value(Done::success());
    };
}

Done EventInterpreter::add_runtime_trigger(core::RuntimeTrigger trigger) {
    auto next = runtime_;
    next.triggers.push_back(std::move(trigger));
    const auto valid = core::validate_runtime_definitions(next, schemas_, registry_);
    if (valid) runtime_ = std::move(next);
    return valid;
}

bool EventInterpreter::remove_runtime_trigger(const AssetId& id) {
    const auto found = find_by_id(runtime_.triggers, id);
    if (found == runtime_.triggers.end()) return false;
    runtime_.triggers.erase(found);
    return true;
}

Done EventInterpreter::set_trigger_enabled(const AssetId& id, bool enabled) {
    const auto found = find_by_id(runtime_.triggers, id);
    if (found != runtime_.triggers.end()) {
        found->data.enabled = enabled;
        return Done::success();
    }
    const auto asset = registry_.find(id);
    if (!asset || asset.value()->kind() != core::AssetKind::trigger_definition) {
        return event_reject("event.unknown_trigger", "There is no such trigger.");
    }
    trigger_overrides_[id] = enabled;
    return Done::success();
}

void set_character_action_handlers(
    EventInterpreter& events, std::function<Character*(const AssetId& actor)> characters) {
    const auto add = [&](const char* type,
                         std::function<ActionResult(Character&, const ActionCall&)> action) {
        // An action that already has a handler keeps it.
        static_cast<void>(events.set_handler(
            type, [characters, action = std::move(action)](const ActionCall& call) {
                Character* character = characters ? characters(call.actor) : nullptr;
                if (!character) {
                    return ActionResult::failure(
                        event_error("event.no_character", "The actor has no character."));
                }
                return action(*character, call);
            }));
    };
    const auto items = [&add](const char* type, bool give) {
        add(type, [give](Character& character, const ActionCall& call) {
            const auto quantity = argument<std::int64_t>(call, "quantity");
            if (quantity <= 0 || !fits_u32(quantity)) return bad_parameter();
            const auto item = argument<AssetId>(call, "item");
            const auto count = static_cast<std::uint32_t>(quantity);
            return no_value(give ? character.inventory().add(item, count)
                                 : character.inventory().remove_item(item, count));
        });
    };
    items("item.give", true);
    items("item.remove", false);

    add("inventory.set_limits", [](Character& character, const ActionCall& call) {
        InventoryLimits limits = character.inventory().limits();
        for (const auto& [name, value] : call.parameters) {
            const auto number = std::get<std::int64_t>(value);
            if (number < 0 || (name == "max_stacks" && !fits_u32(number))) return bad_parameter();
            if (name == "max_stacks") limits.max_stacks = static_cast<std::uint32_t>(number);
            if (name == "max_quantity") limits.max_quantity = static_cast<std::uint64_t>(number);
            if (name == "max_weight") limits.max_weight = static_cast<std::uint64_t>(number);
        }
        return no_value(character.inventory().set_limits(std::move(limits)));
    });
    add("statistic.change", [](Character& character, const ActionCall& call) {
        using Limits = std::numeric_limits<std::int64_t>;
        const auto& name = argument<std::string>(call, "statistic");
        const auto amount = argument<std::int64_t>(call, "amount");
        const auto found = character.base_statistics().find(name);
        const std::int64_t value = found == character.base_statistics().end() ? 0 : found->second;
        if ((amount > 0 && value > Limits::max() - amount) ||
            (amount < 0 && value < Limits::min() - amount)) {
            return bad_parameter();
        }
        return no_value(character.set_statistic(name, value + amount));
    });
    add("movement.set", [](Character& character, const ActionCall& call) {
        namespace capability = core::movement_capability;
        const std::map<std::string, std::uint32_t> names{{"walk", capability::walk},
                                                         {"jump", capability::jump},
                                                         {"swim", capability::swim},
                                                         {"climb", capability::climb},
                                                         {"run", capability::run}};
        const auto found = names.find(argument<std::string>(call, "capability"));
        if (found == names.end()) return bad_parameter();
        const auto current = character.movement_capabilities();
        return no_value(character.set_movement_capabilities(
            argument<bool>(call, "enabled") ? current | found->second : current & ~found->second));
    });
}

} // namespace retroforge::engine
