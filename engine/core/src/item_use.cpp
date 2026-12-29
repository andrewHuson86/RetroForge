#include <retroforge/engine/item_use.hpp>

#include "use_internal.hpp"

#include <optional>

namespace retroforge::engine {

using core::AssetId;
using core::UseTarget;
using detail::event_reject;

core::Result<void> ItemUser::can_use(const Character& user, const ItemUseRequest& request) const {
    using Done = core::Result<void>;
    const auto found = core::find_item_definition(registry_, request.item);
    if (!found) return Done::failure(found.error());
    if (const auto valid = found.value()->validate(); !valid) return valid;
    if (!found.value()->data().use) {
        return event_reject("items.use", "The item cannot be used.");
    }
    const auto& data = *found.value()->data().use;
    const AssetId id = user.instance_id();
    if (!user.available() || user.health() == 0) {
        return event_reject("items.user", "The user cannot act.");
    }
    const AssetId target = data.target == UseTarget::self ? id : request.target;
    for (const auto& grant : data.spells) {
        const auto spell = core::find_spell_definition(registry_, grant.spell);
        if (!spell) return Done::failure(spell.error());
    }
    if (const auto usable = detail::check_use(
            "items",
            {data.target, data.range, request.distance, data.conditions, data.effects,
             data.interaction},
            {request.item, id, target, {}}, effects_, condition_, check_object_,
            perform_object_);
        !usable) {
        return usable;
    }
    // Last, as the handlers above may have changed the inventory.
    if (user.inventory().count(request.item) == 0) {
        return event_reject("items.missing", "The user does not have the item.");
    }
    return Done::success();
}

core::Result<UseResult> ItemUser::use(Character& user, const ItemUseRequest& request) {
    using Used = core::Result<UseResult>;
    if (using_) {
        return Used::failure(detail::event_error("items.busy", "An item is being used."));
    }
    // Cleared on every return.
    using_ = true;
    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    } guard{using_};

    if (const auto usable = can_use(user, request); !usable) return Used::failure(usable.error());
    const auto found = core::find_item_definition(registry_, request.item);
    if (!found) return Used::failure(found.error());
    const auto& item = found.value()->data();
    const auto& data = *item.use;
    const AssetId id = user.instance_id();
    const UseResult result{request.item, id,
                           data.target == UseTarget::self ? id : request.target, {}};

    if (item.consumable) {
        if (const auto taken = user.inventory().remove_item(request.item, 1); !taken) {
            return Used::failure(taken.error());
        }
    }
    std::optional<core::Error> failure;
    const auto note = [&failure](const core::Result<void>& done) {
        if (!done && !failure) failure = done.error();
    };
    if (data.target == UseTarget::object) {
        const auto perform = perform_object_; // It may replace itself.
        note(perform(result, data.interaction));
    }
    for (const auto& effect : data.effects) note(effects_.apply(result.target, effect, id));
    for (const auto& grant : data.spells) {
        note(spells_.grant_temporary(result.target, grant.spell, request.item,
                                     {grant.duration_ms, grant.charges}));
    }
    if (failure) return Used::failure(*failure);
    using_ = false; // The sink may use another item.
    if (sink_) {
        sink_->publish(GameplayNotification{core::TriggerCategory::item_used,
                                            id,
                                            {{"item_id", request.item}, {"quantity", std::int64_t{1}}}});
    }
    return Used::success(result);
}

} // namespace retroforge::engine
