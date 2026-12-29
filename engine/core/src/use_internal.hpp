#pragma once

#include <retroforge/core/use_definition.hpp>
#include <retroforge/engine/character.hpp>
#include <retroforge/engine/effects.hpp>
#include <retroforge/engine/use.hpp>

#include "event_internal.hpp"

#include <cstdint>
#include <string>
#include <vector>

// The validation that spells and usable items share.
namespace retroforge::engine::detail {

struct UseCheck {
    core::UseTarget target;
    std::uint32_t range;
    std::uint32_t distance;
    const std::vector<std::string>& conditions;
    const std::vector<core::AssetId>& effects;
    const std::string& interaction;
};

// Changes nothing. use.target is already the user for a self use. domain starts
// the error codes, such as "spells".
inline core::Result<void> check_use(const std::string& domain, const UseCheck& check,
                                    const UseResult& use,
                                    const EffectStore& effects,
                                    const UseConditionHandler& condition,
                                    const UseObjectHandler& check_object,
                                    const UseObjectHandler& perform_object) {
    const auto reject = [&domain](const char* code, const char* message) {
        return core::Result<void>::failure(
            {core::ErrorCategory::invalid_argument, domain + code, message});
    };
    if (use.target.is_null()) return reject(".target", "A target is needed.");
    if (check.range > 0 && use.target != use.user && check.distance > check.range) {
        return reject(".range", "The target is out of range.");
    }
    for (const auto& name : check.conditions) {
        if (!condition || !condition(use.user, name)) {
            return reject(".requirement", "A requirement is not met.");
        }
    }
    for (const auto& effect : check.effects) {
        if (const auto usable = effects.can_apply(use.target, effect); !usable) return usable;
    }
    if (check.target == core::UseTarget::object) {
        if (!check_object || !perform_object) {
            return reject(".handler", "Object uses have no handler.");
        }
        return check_object(use, check.interaction);
    }
    return core::Result<void>::success();
}

} // namespace retroforge::engine::detail
