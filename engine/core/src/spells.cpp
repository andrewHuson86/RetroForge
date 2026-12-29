#include <retroforge/engine/spells.hpp>

#include "event_internal.hpp"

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
    if (target.is_null()) return event_reject("spells.target", "The spell needs a target.");
    if (data.range > 0 && target != id && request.distance > data.range) {
        return event_reject("spells.range", "The target is out of range.");
    }
    for (const auto& condition : data.conditions) {
        if (!condition_ || !condition_(id, condition)) {
            return event_reject("spells.requirement", "A requirement is not met.");
        }
    }
    if (data.health_cost > 0 && caster.health() <= data.health_cost) {
        return event_reject("spells.cost", "The caster cannot pay the cost.");
    }
    for (const auto& [item, quantity] : data.item_costs) {
        if (caster.inventory().count(item) < quantity) {
            return event_reject("spells.cost", "The caster cannot pay the cost.");
        }
    }
    for (const auto& effect : data.effects) {
        if (const auto usable = effects_.can_apply(target, effect); !usable) return usable;
    }
    if (data.target == SpellTarget::object) {
        if (!check_object_ || !perform_object_) {
            return event_reject("spells.handler", "Object spells have no handler.");
        }
        return check_object_({request.spell, id, target, {}}, data.interaction);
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

} // namespace retroforge::engine
