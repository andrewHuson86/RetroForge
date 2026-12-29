#pragma once

#include <retroforge/core/quest_definition.hpp>

#include <vector>

#include <nlohmann/json.hpp>

// Requirements have one form wherever they appear.
namespace retroforge::core::detail {

[[nodiscard]] bool valid_requirement(const QuestRequirement& need);
[[nodiscard]] nlohmann::ordered_json write_requirements(
    const std::vector<QuestRequirement>& requirements);
[[nodiscard]] bool read_requirement(const nlohmann::ordered_json& object, QuestRequirement& need);

} // namespace retroforge::core::detail
