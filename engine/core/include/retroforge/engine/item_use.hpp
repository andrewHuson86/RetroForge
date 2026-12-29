#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/engine/character.hpp>
#include <retroforge/engine/domain_notification.hpp>
#include <retroforge/engine/effects.hpp>
#include <retroforge/engine/spells.hpp>
#include <retroforge/engine/use.hpp>

#include <cstdint>
#include <utility>

namespace retroforge::engine {

struct ItemUseRequest {
    core::AssetId item{};     // Item definition the user holds.
    core::AssetId target{};   // Ignored for self uses.
    std::uint32_t distance{}; // Measured by the game, in range units.
};

// Uses the items characters hold, under the same rules as spells. It has no
// state to save. The registry and stores must outlive it. Not thread safe.
class ItemUser {
public:
    ItemUser(const core::AssetRegistry& registry, EffectStore& effects, SpellStore& spells)
        : registry_(registry), effects_(effects), spells_(spells) {}
    ItemUser(const ItemUser&) = delete;
    ItemUser& operator=(const ItemUser&) = delete;

    // Receives item_used after each successful use. It must outlive this.
    void set_sink(IDomainNotificationSink* sink) noexcept { sink_ = sink; }
    // Without a handler, no condition is met.
    void set_condition_handler(UseConditionHandler handler) { condition_ = std::move(handler); }
    // Both are needed to use items on objects. check must change nothing.
    void set_object_handlers(UseObjectHandler check, UseObjectHandler perform) {
        check_object_ = std::move(check);
        perform_object_ = std::move(perform);
    }

    // Success if the use would be accepted now. Changes nothing.
    [[nodiscard]] core::Result<void> can_use(const Character& user,
                                             const ItemUseRequest& request) const;
    // A rejected use changes nothing. An accepted one takes one unit of a
    // consumable item and then acts; a failure while acting is returned but the
    // unit is not returned. A spell grant has the item definition as its source.
    // Fails if called during another use.
    [[nodiscard]] core::Result<UseResult> use(Character& user, const ItemUseRequest& request);

private:
    const core::AssetRegistry& registry_;
    EffectStore& effects_;
    SpellStore& spells_;
    UseConditionHandler condition_;
    UseObjectHandler check_object_;
    UseObjectHandler perform_object_;
    IDomainNotificationSink* sink_{};
    bool using_{};
};

} // namespace retroforge::engine
