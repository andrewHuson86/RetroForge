#include <retroforge/engine/spells.hpp>

#include "event_internal.hpp"
#include "use_internal.hpp"

#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using core::AssetId;
using core::SpellTarget;
using Done = core::Result<void>;
using Cast = core::Result<SpellResult>;
using Json = nlohmann::ordered_json;
using detail::event_reject;

Done unreadable() {
    return Done::failure({core::ErrorCategory::serialization, "spells.invalid_document",
                          "The spell document is invalid."});
}

bool read_id(const Json& object, const char* key, AssetId& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    const auto id = AssetId::parse(it->get<std::string>());
    if (!id) return false;
    output = id.value();
    return !output.is_null();
}

bool read_number(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

// The source whose grant expires first; untimed grants are last.
AssetId first_to_expire(const std::map<AssetId, SpellGrant>& grants) {
    AssetId source;
    std::uint64_t best = std::numeric_limits<std::uint64_t>::max();
    for (const auto& [id, grant] : grants) {
        const std::uint64_t left =
            grant.remaining_ms ? grant.remaining_ms : std::uint64_t{1} << 32;
        if (left < best) {
            best = left;
            source = id;
        }
    }
    return source;
}

} // namespace

Done SpellStore::grant_temporary(const AssetId& caster, const AssetId& spell,
                                 const AssetId& source, SpellGrant grant) {
    if (caster.is_null() || source.is_null()) {
        return event_reject("spells.grant", "The caster and source must not be null.");
    }
    const auto found = core::find_spell_definition(registry_, spell);
    if (!found) return Done::failure(found.error());
    grants_[{caster, spell}][source] = grant;
    return Done::success();
}

Done SpellStore::revoke(const AssetId& caster, const AssetId& spell, const AssetId& source) {
    const auto found = grants_.find({caster, spell});
    if (found == grants_.end() || found->second.erase(source) == 0) {
        return event_reject("spells.grant", "The source has not granted the spell.");
    }
    if (found->second.empty()) grants_.erase(found);
    return Done::success();
}

bool SpellStore::has_permanent_access(const AssetId& caster, const AssetId& spell) const {
    const auto found = core::find_spell_definition(registry_, spell);
    return found && skills_.has_ability(caster, found.value()->data().ability);
}

bool SpellStore::has_access(const AssetId& caster, const AssetId& spell) const {
    return grants_.contains({caster, spell}) || has_permanent_access(caster, spell);
}

const SpellGrant* SpellStore::temporary(const AssetId& caster, const AssetId& spell,
                                        const AssetId& source) const noexcept {
    const auto found = grants_.find({caster, spell});
    if (found == grants_.end()) return nullptr;
    const auto grant = found->second.find(source);
    return grant == found->second.end() ? nullptr : &grant->second;
}

std::uint32_t SpellStore::cooldown_ms(const AssetId& caster, const AssetId& spell) const noexcept {
    const auto found = cooldowns_.find({caster, spell});
    return found == cooldowns_.end() ? 0 : found->second;
}

Done SpellStore::can_cast(const Character& caster, const SpellRequest& request) const {
    const auto found = core::find_spell_definition(registry_, request.spell);
    if (!found) return Done::failure(found.error());
    if (const auto valid = found.value()->validate(); !valid) return valid;
    const auto& data = found.value()->data();
    const auto& id = caster.instance_id();
    if (!caster.available() || caster.health() == 0) {
        return event_reject("spells.caster", "The caster cannot act.");
    }
    if (!has_access(id, request.spell)) {
        return event_reject("spells.access", "The caster does not have the spell.");
    }
    if (cooldown_ms(id, request.spell) > 0) {
        return event_reject("spells.cooldown", "The spell is cooling down.");
    }
    const AssetId target = data.target == SpellTarget::self ? id : request.target;
    // Also changes nothing; first, as its handlers may change the costs below.
    if (const auto usable = detail::check_use(
            "spells",
            {data.target, data.range, request.distance, data.conditions, data.effects,
             data.interaction},
            {request.spell, id, target, {}}, effects_, condition_, check_object_,
            perform_object_);
        !usable) {
        return usable;
    }
    if (data.health_cost > 0 && caster.health() <= data.health_cost) {
        return event_reject("spells.cost", "The caster cannot pay the cost.");
    }
    for (const auto& [item, quantity] : data.item_costs) {
        if (caster.inventory().count(item) < quantity) {
            return event_reject("spells.cost", "The caster cannot pay the cost.");
        }
    }
    if (!data.currency_costs.empty()) {
        const Wallet* wallet = wallet_ ? wallet_(id) : nullptr;
        for (const auto& [currency, amount] : data.currency_costs) {
            if (!wallet || wallet->balance(currency) < amount) {
                return event_reject("spells.cost", "The caster cannot pay the cost.");
            }
        }
    }
    return Done::success();
}

Cast SpellStore::cast(Character& caster, const SpellRequest& request) {
    if (casting_) {
        return Cast::failure(detail::event_error("spells.busy", "A spell is being cast."));
    }
    // Cleared on every return.
    casting_ = true;
    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    } guard{casting_};

    if (const auto usable = can_cast(caster, request); !usable) {
        return Cast::failure(usable.error());
    }
    const auto found = core::find_spell_definition(registry_, request.spell);
    if (!found) return Cast::failure(found.error());
    const auto& data = found.value()->data();
    const AssetId id = caster.instance_id();
    SpellResult result{request.spell, id,
                       data.target == SpellTarget::self ? id : request.target, {}};

    // Choose the access before paying, as payment listeners may change it.
    if (!has_permanent_access(id, request.spell)) {
        const auto held = grants_.find({id, request.spell});
        if (held != grants_.end()) {
            result.source = first_to_expire(held->second);
            auto& grant = held->second.at(result.source);
            if (grant.charges > 0 && --grant.charges == 0) held->second.erase(result.source);
            if (held->second.empty()) grants_.erase(held);
        }
    }
    if (data.cooldown_ms > 0) cooldowns_[{id, request.spell}] = data.cooldown_ms;

    std::optional<core::Error> failure;
    const auto note = [&failure](const Done& done) {
        if (!done && !failure) failure = done.error();
    };
    if (data.health_cost > 0) note(caster.set_health(caster.health() - data.health_cost));
    for (const auto& [item, quantity] : data.item_costs) {
        note(caster.inventory().remove_item(item, quantity));
    }
    if (!data.currency_costs.empty()) {
        Wallet* wallet = wallet_ ? wallet_(id) : nullptr;
        for (const auto& [currency, amount] : data.currency_costs) {
            note(wallet ? wallet->remove(currency, amount)
                        : event_reject("spells.cost", "The wallet is gone."));
        }
    }
    if (data.target == SpellTarget::object) {
        const auto perform = perform_object_; // It may replace itself.
        note(perform(result, data.interaction));
    }
    for (const auto& effect : data.effects) note(effects_.apply(result.target, effect, id));
    return failure ? Cast::failure(*failure) : Cast::success(result);
}

void SpellStore::update(std::uint32_t delta_ms) {
    for (auto entry = cooldowns_.begin(); entry != cooldowns_.end();) {
        if (entry->second <= delta_ms) {
            entry = cooldowns_.erase(entry);
        } else {
            entry->second -= delta_ms;
            ++entry;
        }
    }
    for (auto entry = grants_.begin(); entry != grants_.end();) {
        std::erase_if(entry->second, [delta_ms](auto& held) {
            auto& left = held.second.remaining_ms;
            if (left == 0) return false;
            if (left <= delta_ms) return true;
            left -= delta_ms;
            return false;
        });
        entry = entry->second.empty() ? grants_.erase(entry) : std::next(entry);
    }
}

core::Result<std::string> SpellStore::serialize() const {
    using Saved = core::Result<std::string>;
    if (casting_) {
        return Saved::failure(detail::event_error("spells.busy", "A spell is being cast."));
    }
    Json grants = Json::array();
    for (const auto& [key, sources] : grants_) {
        for (const auto& [source, grant] : sources) {
            grants.push_back({{"caster_id", key.first.to_string()},
                              {"spell_id", key.second.to_string()},
                              {"source_id", source.to_string()},
                              {"remaining_ms", grant.remaining_ms},
                              {"charges", grant.charges}});
        }
    }
    Json cooldowns = Json::array();
    for (const auto& [key, left] : cooldowns_) {
        cooldowns.push_back({{"caster_id", key.first.to_string()},
                             {"spell_id", key.second.to_string()},
                             {"remaining_ms", left}});
    }
    return Saved::success(Json{{"format_version", 1},
                               {"spells",
                                {{"grants", std::move(grants)},
                                 {"cooldowns", std::move(cooldowns)}}}}
                              .dump(2));
}

Done SpellStore::load(std::string_view serialized) {
    if (casting_) return event_reject("spells.busy", "A spell is being cast.");
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("spells")) {
        return unreadable();
    }
    const Json& spells = document["spells"];
    if (!spells.is_object() || !spells.contains("grants") || !spells["grants"].is_array() ||
        !spells.contains("cooldowns") || !spells["cooldowns"].is_array()) {
        return unreadable();
    }
    std::map<Key, Grants> grants;
    for (const auto& entry : spells["grants"]) {
        Key key;
        AssetId source;
        SpellGrant grant;
        if (!entry.is_object() || !read_id(entry, "caster_id", key.first) ||
            !read_id(entry, "spell_id", key.second) || !read_id(entry, "source_id", source) ||
            !read_number(entry, "remaining_ms", grant.remaining_ms) ||
            !read_number(entry, "charges", grant.charges)) {
            return unreadable();
        }
        const auto found = core::find_spell_definition(registry_, key.second);
        if (!found) return Done::failure(found.error());
        if (!grants[key].emplace(source, grant).second) return unreadable();
    }
    std::map<Key, std::uint32_t> cooldowns;
    for (const auto& entry : spells["cooldowns"]) {
        Key key;
        std::uint32_t left = 0;
        if (!entry.is_object() || !read_id(entry, "caster_id", key.first) ||
            !read_id(entry, "spell_id", key.second) ||
            !read_number(entry, "remaining_ms", left) || left == 0) {
            return unreadable();
        }
        const auto found = core::find_spell_definition(registry_, key.second);
        if (!found) return Done::failure(found.error());
        if (left > found.value()->data().cooldown_ms || !cooldowns.emplace(key, left).second) {
            return unreadable();
        }
    }
    grants_.swap(grants);
    cooldowns_.swap(cooldowns);
    return Done::success();
}

namespace {

Done grant_reward(SpellStore& spells, const AssetId& caster, const std::string& type,
                  const AssetId& spell, std::int64_t amount) {
    if (amount <= 0 || amount > std::numeric_limits<std::uint32_t>::max()) {
        return event_reject("spells.grant", "The reward amount is out of range.");
    }
    SpellGrant grant;
    (type == "spell_timed" ? grant.remaining_ms : grant.charges) =
        static_cast<std::uint32_t>(amount);
    return spells.grant_temporary(caster, spell, spell, grant);
}

} // namespace

void set_spell_reward_handlers(QuestLog& log, SpellStore& spells) {
    for (const char* type : {"spell_timed", "spell_charges"}) {
        log.set_reward_handler(type, [&spells](const auto& owner, const auto& reward) {
            return grant_reward(spells, owner, reward.type, reward.target, reward.amount);
        });
    }
}

void set_spell_reward_handlers(ProgressionStore& progression, SpellStore& spells) {
    for (const char* type : {"spell_timed", "spell_charges"}) {
        progression.set_reward_handler(type, [&spells](const auto& character, const auto& reward) {
            const auto granted =
                grant_reward(spells, character, reward.type, reward.target, reward.amount);
            return granted ? core::Result<RewardChange>::success({0, reward.amount})
                           : core::Result<RewardChange>::failure(granted.error());
        });
    }
}

void set_spell_action_handlers(EventInterpreter& events, SpellStore& spells) {
    // An action that already has a handler keeps it.
    static_cast<void>(events.set_handler("spell.grant", [&spells](const ActionCall& call) {
        SpellGrant grant;
        const auto read = [&call](const char* name, std::uint32_t& output) {
            if (!call.parameters.contains(name)) return true;
            const auto value = detail::argument<std::int64_t>(call, name);
            if (value < 0 || value > std::numeric_limits<std::uint32_t>::max()) return false;
            output = static_cast<std::uint32_t>(value);
            return true;
        };
        if (!read("duration_ms", grant.remaining_ms) || !read("charges", grant.charges)) {
            return detail::no_value(
                event_reject("spells.grant", "The duration or charges are out of range."));
        }
        const auto& spell = detail::argument<AssetId>(call, "spell");
        const auto source = call.parameters.contains("source")
                                ? detail::argument<AssetId>(call, "source")
                                : spell;
        return detail::no_value(spells.grant_temporary(call.actor, spell, source, grant));
    }));
}

} // namespace retroforge::engine
