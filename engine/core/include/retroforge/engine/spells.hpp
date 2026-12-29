#pragma once

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/spell_definition.hpp>
#include <retroforge/engine/character.hpp>
#include <retroforge/engine/currency.hpp>
#include <retroforge/engine/effects.hpp>
#include <retroforge/engine/skills.hpp>
#include <retroforge/engine/use.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>

namespace retroforge::engine {

// One source's temporary access to a spell.
struct SpellGrant {
    std::uint32_t remaining_ms{}; // 0 lasts until revoked.
    std::uint32_t charges{};      // 0 is unlimited.
};

struct SpellRequest {
    core::AssetId spell{};
    core::AssetId target{};   // Ignored for self spells.
    std::uint32_t distance{}; // Measured by the game, in range units.
};

using SpellResult = UseResult;
using SpellConditionHandler = UseConditionHandler;
using SpellObjectHandler = UseObjectHandler;
// The wallet paying a caster's currency costs; null if they have none.
using SpellWalletHandler = std::function<Wallet*(const core::AssetId& caster)>;

// Spell access, cooldowns and casting in one playthrough. Permanent access is
// the spell's ability in the skill store and is not held here. The registry and
// stores must outlive this store. Not thread safe.
class SpellStore {
public:
    SpellStore(const core::AssetRegistry& registry, const SkillStore& skills, EffectStore& effects)
        : registry_(registry), skills_(skills), effects_(effects) {}
    SpellStore(const SpellStore&) = delete;
    SpellStore& operator=(const SpellStore&) = delete;

    // Without a handler, no condition is met.
    void set_condition_handler(SpellConditionHandler handler) { condition_ = std::move(handler); }
    // Both are needed to cast at objects. check must change nothing.
    void set_object_handlers(SpellObjectHandler check, SpellObjectHandler perform) {
        check_object_ = std::move(check);
        perform_object_ = std::move(perform);
    }

    // Needed to cast spells with currency costs.
    void set_wallet_handler(SpellWalletHandler handler) { wallet_ = std::move(handler); }

    // Replaces any grant of the spell by the same source.
    [[nodiscard]] core::Result<void> grant_temporary(const core::AssetId& caster,
                                                     const core::AssetId& spell,
                                                     const core::AssetId& source,
                                                     SpellGrant grant);
    [[nodiscard]] core::Result<void> revoke(const core::AssetId& caster,
                                            const core::AssetId& spell,
                                            const core::AssetId& source);

    [[nodiscard]] bool has_permanent_access(const core::AssetId& caster,
                                            const core::AssetId& spell) const;
    [[nodiscard]] bool has_access(const core::AssetId& caster, const core::AssetId& spell) const;
    // Null if the source has no grant.
    [[nodiscard]] const SpellGrant* temporary(const core::AssetId& caster,
                                              const core::AssetId& spell,
                                              const core::AssetId& source) const noexcept;
    [[nodiscard]] std::uint32_t cooldown_ms(const core::AssetId& caster,
                                            const core::AssetId& spell) const noexcept;

    // Success if the cast would be accepted now. Changes nothing.
    [[nodiscard]] core::Result<void> can_cast(const Character& caster,
                                              const SpellRequest& request) const;
    // A rejected cast changes nothing. An accepted one pays the costs, starts
    // the cooldown, uses a charge and then acts; a failure while acting is
    // returned but nothing is refunded. Permanent access uses no charge;
    // otherwise the grant that expires first is used. Fails if called during
    // another cast.
    [[nodiscard]] core::Result<SpellResult> cast(Character& caster, const SpellRequest& request);

    // Expires grants and cooldowns.
    void update(std::uint32_t delta_ms);

    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces all grants and cooldowns with saved ones.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);

private:
    using Key = std::pair<core::AssetId, core::AssetId>; // Caster and spell.
    using Grants = std::map<core::AssetId, SpellGrant>;  // By source.

    const core::AssetRegistry& registry_;
    const SkillStore& skills_;
    EffectStore& effects_;
    SpellConditionHandler condition_;
    SpellObjectHandler check_object_;
    SpellObjectHandler perform_object_;
    SpellWalletHandler wallet_;
    std::map<Key, Grants> grants_;
    std::map<Key, std::uint32_t> cooldowns_;
    bool casting_{};
};

// Quest and level rewards of types "spell_timed" (amount in milliseconds) and
// "spell_charges" (amount in casts) grant temporary access to the target spell,
// with the spell as the source, so a later reward replaces an earlier one. The
// "spell.grant" action grants it to the actor; without a source, the spell is
// the source. The spell store must outlive the others.
void set_spell_reward_handlers(QuestLog& log, SpellStore& spells);
void set_spell_reward_handlers(ProgressionStore& progression, SpellStore& spells);
void set_spell_action_handlers(EventInterpreter& events, SpellStore& spells);

} // namespace retroforge::engine
