#pragma once

#include <retroforge/core/result.hpp>
#include <retroforge/core/identifiers.hpp>

#include <functional>
#include <string>

namespace retroforge::engine {

// What a successful spell cast or item use did.
struct UseResult {
    core::AssetId definition{}; // The spell or item used.
    core::AssetId user{};
    core::AssetId target{}; // The user for a self use.
    core::AssetId source{}; // Of the temporary spell access used; otherwise null.
};

// Answers a use condition. It must not throw.
using UseConditionHandler =
    std::function<bool(const core::AssetId& user, const std::string& condition)>;
// Checks or performs an interaction with a world object. It must not throw.
using UseObjectHandler =
    std::function<core::Result<void>(const UseResult& use, const std::string& interaction)>;

} // namespace retroforge::engine
