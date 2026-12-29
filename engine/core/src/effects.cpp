#include <retroforge/engine/effects.hpp>

#include "event_internal.hpp"

#include <algorithm>
#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using core::AssetId;
using core::EffectPhase;
using core::EffectStacking;
using core::EffectTiming;
using Done = core::Result<void>;
using Count = core::Result<std::size_t>;
using Json = nlohmann::ordered_json;
using detail::event_reject;

Done unreadable() {
    return Done::failure({core::ErrorCategory::serialization, "effects.invalid_document",
                          "The effect document is invalid."});
}

bool read_id(const Json& object, const char* key, AssetId& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    const auto id = AssetId::parse(it->get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read_number(const Json& object, const char* key, std::uint64_t maximum,
                 std::uint64_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_unsigned()) return false;
    output = it->get<std::uint64_t>();
    return output <= maximum;
}

} // namespace

EffectStore::Instance* EffectStore::find(const AssetId& target, const AssetId& effect) {
    const auto found = targets_.find(target);
    if (found == targets_.end()) return nullptr;
    for (auto& instance : found->second) {
        if (instance.state.effect_id == effect) return &instance;
    }
    return nullptr;
}

void EffectStore::queue(std::function<void()> run) {
    pending_.push_back({depth_ + 1, std::move(run)});
}

void EffectStore::publish(DomainNotification notification) {
    queue([this, notification = std::move(notification)] {
        if (sink_) sink_->publish(notification);
    });
}

void EffectStore::run_actions(const AssetId& target, const core::EffectDefinition& definition,
                              EffectPhase phase, std::uint32_t stacks) {
    for (const auto& action : definition.data().actions) {
        if (action.phase != phase) continue;
        queue([this, target, type = action.type, name = action.name,
               amount = action.amount * static_cast<std::int64_t>(stacks)] {
            const auto handler = handlers_.find(type);
            Done done = event_reject("effects.handler", "An effect action has no handler.");
            if (handler != handlers_.end() && handler->second) {
                const auto call = handler->second; // It may replace itself.
                done = call(target, name, amount);
            }
            if (!done && !failure_) failure_ = done.error();
        });
    }
}

Done EffectStore::drain() {
    if (draining_) return Done::success(); // The outer call delivers them.
    draining_ = true;
    while (!pending_.empty()) {
        const Delivery next = std::move(pending_.front());
        pending_.pop_front();
        depth_ = next.depth;
        next.run();
    }
    depth_ = 0;
    draining_ = false;
    // update() collects failures over all its steps.
    if (updating_ || !failure_) return Done::success();
    const auto error = *failure_;
    failure_.reset();
    return Done::failure(error);
}

void EffectStore::end(const AssetId& target, const AssetId& effect, EffectEnd reason) {
    const auto found = targets_.find(target);
    if (found == targets_.end()) return;
    auto& list = found->second;
    const auto it = std::find_if(list.begin(), list.end(), [&](const Instance& instance) {
        return instance.state.effect_id == effect;
    });
    if (it == list.end()) return;
    const Instance ended = std::move(*it);
    list.erase(it);
    if (list.empty()) targets_.erase(found);
    const EffectRef ref{target, ended.state.source_id, effect};
    const bool expired = reason == EffectEnd::expired;
    run_actions(target, *ended.definition, expired ? EffectPhase::expire : EffectPhase::remove,
                ended.state.stacks);
    if (expired) {
        publish(EffectExpired{ref, ended.state.stacks});
    } else {
        publish(EffectRemoved{ref, ended.state.stacks, reason});
    }
}

Done EffectStore::can_apply(const AssetId& target, const AssetId& effect) const {
    if (target.is_null()) return event_reject("effects.target", "The target must not be null.");
    if (depth_ >= max_chain) {
        return event_reject("effects.recursion", "Effects applied each other too many times.");
    }
    const auto found = core::find_effect_definition(registry_, effect);
    if (!found) return Done::failure(found.error());
    if (const auto valid = found.value()->validate(); !valid) return valid;
    const auto& data = found.value()->data();
    for (const auto& action : data.actions) {
        const auto handler = handlers_.find(action.type);
        if (handler == handlers_.end() || !handler->second) {
            return event_reject("effects.handler", "An effect action has no handler.");
        }
    }
    if (data.stacking == EffectStacking::reject && data.timing != EffectTiming::immediate) {
        for (const auto& state : active(target)) {
            if (state.effect_id == effect) {
                return event_reject("effects.active", "The target already has the effect.");
            }
        }
    }
    return Done::success();
}

Done EffectStore::apply(const AssetId& target, const AssetId& effect, const AssetId& source) {
    if (const auto usable = can_apply(target, effect); !usable) return usable;
    const auto found = core::find_effect_definition(registry_, effect);
    if (!found) return Done::failure(found.error());
    const auto& definition = found.value();
    const auto& data = definition->data();
    const EffectRef ref{target, source, effect};
    if (data.timing == EffectTiming::immediate) {
        run_actions(target, *definition, EffectPhase::apply, 1);
        publish(EffectApplied{ref, 1});
        return drain();
    }

    if (auto* held = find(target, effect)) {
        if (data.stacking != EffectStacking::replace) {
            const auto before = held->state.stacks;
            held->state.source_id = source;
            held->state.remaining_ms = data.duration_ms; // Ticks keep their rhythm.
            if (data.stacking == EffectStacking::stack && before < data.max_stacks) {
                ++held->state.stacks;
                run_actions(target, *definition, EffectPhase::apply, 1);
            }
            publish(EffectChanged{ref, before, held->state.stacks});
            return drain();
        }
        end(target, effect, EffectEnd::replaced);
    }
    if (!data.group.empty()) {
        std::vector<AssetId> same;
        for (const auto& instance : targets_[target]) {
            if (instance.definition->data().group == data.group) {
                same.push_back(instance.state.effect_id);
            }
        }
        for (const auto& id : same) end(target, id, EffectEnd::replaced);
    }
    targets_[target].push_back(
        {definition,
         {effect, source, 1, data.duration_ms, data.interval_ms, next_sequence_++}});
    run_actions(target, *definition, EffectPhase::apply, 1);
    publish(EffectApplied{ref, 1});
    return drain();
}

Done EffectStore::remove(const AssetId& target, const AssetId& effect) {
    if (!find(target, effect)) {
        return event_reject("effects.inactive", "The target does not have the effect.");
    }
    end(target, effect, EffectEnd::removed);
    return drain();
}

Count EffectStore::dispel(const AssetId& target, core::EffectPolarity polarity) {
    std::vector<AssetId> matching;
    for (const auto& state : active(target)) {
        const auto& data = find(target, state.effect_id)->definition->data();
        if (data.dispellable && data.polarity == polarity) matching.push_back(state.effect_id);
    }
    for (const auto& id : matching) end(target, id, EffectEnd::dispelled);
    const auto done = drain();
    return done ? Count::success(matching.size()) : Count::failure(done.error());
}

Count EffectStore::remove_all(const AssetId& target) {
    const auto all = active(target);
    for (const auto& state : all) end(target, state.effect_id, EffectEnd::removed);
    const auto done = drain();
    return done ? Count::success(all.size()) : Count::failure(done.error());
}

Done EffectStore::update(std::uint32_t delta_ms) {
    if (draining_) return event_reject("effects.busy", "Effects are being delivered.");
    if (delta_ms > max_update_ms) {
        return event_reject("effects.delta", "The time step is too long.");
    }
    updating_ = true;
    while (delta_ms > 0) {
        std::uint32_t step = delta_ms;
        for (const auto& [target, list] : targets_) {
            for (const auto& instance : list) {
                const auto& state = instance.state;
                if (state.remaining_ms > 0) step = std::min(step, state.remaining_ms);
                if (state.next_tick_ms > 0) step = std::min(step, state.next_tick_ms);
            }
        }
        delta_ms -= step;

        struct Due {
            AssetId target;
            AssetId effect;
            std::uint64_t sequence;
            bool tick;
            bool expiry;
        };
        std::vector<Due> due;
        for (auto& [target, list] : targets_) {
            for (auto& instance : list) {
                auto& state = instance.state;
                Due entry{target, state.effect_id, state.sequence, false, false};
                if (state.next_tick_ms > 0) {
                    state.next_tick_ms -= step;
                    entry.tick = state.next_tick_ms == 0;
                    if (entry.tick) state.next_tick_ms = instance.definition->data().interval_ms;
                }
                if (state.remaining_ms > 0) {
                    state.remaining_ms -= step;
                    entry.expiry = state.remaining_ms == 0;
                }
                // An expiring instance has no time left until it is ended below.
                if (entry.tick || entry.expiry) due.push_back(entry);
            }
        }
        for (const auto& entry : due) {
            // Earlier deliveries may have removed, replaced or refreshed it.
            auto* held = find(entry.target, entry.effect);
            if (!held || held->state.sequence != entry.sequence) continue;
            if (entry.tick) {
                const auto stacks = held->state.stacks;
                run_actions(entry.target, *held->definition, EffectPhase::tick, stacks);
                publish(EffectTicked{{entry.target, held->state.source_id, entry.effect}, stacks});
                static_cast<void>(drain());
                held = find(entry.target, entry.effect);
                if (!held || held->state.sequence != entry.sequence) continue;
            }
            if (entry.expiry && held->state.remaining_ms == 0) {
                end(entry.target, entry.effect, EffectEnd::expired);
                static_cast<void>(drain());
            }
        }
    }
    updating_ = false;
    return drain(); // Reports the first failure.
}

std::vector<ActiveEffect> EffectStore::active(const AssetId& target) const {
    std::vector<ActiveEffect> result;
    const auto found = targets_.find(target);
    if (found == targets_.end()) return result;
    for (const auto& instance : found->second) result.push_back(instance.state);
    return result;
}

core::EquipmentStats EffectStore::modifiers(const AssetId& target) const {
    core::EquipmentStats total;
    const auto found = targets_.find(target);
    if (found == targets_.end()) return total;
    // Each term is bounded, so reaching the integer limits would need millions.
    for (const auto& instance : found->second) {
        for (const auto& [name, amount] : instance.definition->data().modifiers) {
            total[name] += amount * static_cast<std::int64_t>(instance.state.stacks);
        }
    }
    return total;
}

core::Result<std::string> EffectStore::serialize() const {
    using Saved = core::Result<std::string>;
    if (draining_ || updating_) {
        return Saved::failure(
            event_reject("effects.busy", "Effects are being delivered.").error());
    }
    Json active = Json::array();
    for (const auto& [target, list] : targets_) {
        for (const auto& instance : list) {
            const auto& state = instance.state;
            active.push_back({{"target_id", target.to_string()},
                              {"effect_id", state.effect_id.to_string()},
                              {"source_id", state.source_id.to_string()},
                              {"stacks", state.stacks},
                              {"remaining_ms", state.remaining_ms},
                              {"next_tick_ms", state.next_tick_ms},
                              {"sequence", state.sequence}});
        }
    }
    return Saved::success(Json{{"format_version", 1},
                               {"effects",
                                {{"next_sequence", next_sequence_},
                                 {"active", std::move(active)}}}}
                              .dump(2));
}

Done EffectStore::load(std::string_view serialized) {
    if (draining_ || updating_) {
        return event_reject("effects.busy", "Effects are being delivered.");
    }
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("effects")) {
        return unreadable();
    }
    const Json& effects = document["effects"];
    std::uint64_t next = 0;
    if (!effects.is_object() || !effects.contains("active") || !effects["active"].is_array() ||
        !read_number(effects, "next_sequence", std::numeric_limits<std::uint64_t>::max(),
                     next)) {
        return unreadable();
    }
    std::map<AssetId, std::vector<Instance>> targets;
    std::set<std::uint64_t> sequences;
    for (const auto& entry : effects["active"]) {
        AssetId target;
        ActiveEffect state;
        if (!entry.is_object() || !read_id(entry, "target_id", target) || target.is_null() ||
            !read_id(entry, "effect_id", state.effect_id) ||
            !read_id(entry, "source_id", state.source_id)) {
            return unreadable();
        }
        const auto definition = core::find_effect_definition(registry_, state.effect_id);
        if (!definition) return Done::failure(definition.error());
        if (const auto valid = definition.value()->validate(); !valid) return valid;
        const auto& data = definition.value()->data();
        std::uint64_t stacks = 0, remaining = 0, tick = 0;
        if (data.timing == EffectTiming::immediate ||
            !read_number(entry, "stacks", data.max_stacks, stacks) || stacks == 0 ||
            !read_number(entry, "remaining_ms", data.duration_ms, remaining) ||
            (remaining == 0) != (data.duration_ms == 0) ||
            !read_number(entry, "next_tick_ms", data.interval_ms, tick) ||
            (tick == 0) != (data.interval_ms == 0) ||
            !read_number(entry, "sequence", next, state.sequence) || state.sequence == 0 ||
            state.sequence == next || !sequences.insert(state.sequence).second) {
            return unreadable();
        }
        state.stacks = static_cast<std::uint32_t>(stacks);
        state.remaining_ms = static_cast<std::uint32_t>(remaining);
        state.next_tick_ms = static_cast<std::uint32_t>(tick);
        auto& list = targets[target];
        for (const auto& other : list) {
            if (other.state.effect_id == state.effect_id ||
                (!data.group.empty() && other.definition->data().group == data.group)) {
                return unreadable();
            }
        }
        list.push_back({definition.value(), state});
    }
    for (auto& [target, list] : targets) {
        std::sort(list.begin(), list.end(), [](const Instance& a, const Instance& b) {
            return a.state.sequence < b.state.sequence;
        });
    }
    targets_.swap(targets);
    next_sequence_ = next;
    return Done::success();
}

void set_health_effect_handler(EffectStore& effects,
                               std::function<Character*(const AssetId&)> find) {
    effects.set_handler("health", [find = std::move(find)](const AssetId& target,
                                                           const std::string&,
                                                           std::int64_t amount) -> Done {
        Character* character = find ? find(target) : nullptr;
        if (!character) return event_reject("effects.target", "There is no such character.");
        const auto health = std::clamp<std::int64_t>(
            static_cast<std::int64_t>(character->health()) + amount, 0,
            character->max_health());
        return character->set_health(static_cast<std::uint32_t>(health));
    });
}

} // namespace retroforge::engine
