#pragma once

// Private JSON form of ItemProperty maps, shared by the definition codecs.
#include <retroforge/core/item_definition.hpp>

#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {

inline bool read_properties(const nlohmann::ordered_json& object, const char* key,
                            std::map<std::string, ItemProperty>& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_object()) return false;
    for (const auto& [name, value] : it->items()) {
        if (value.is_boolean()) {
            output[name] = value.get<bool>();
        } else if (value.is_number_unsigned()) {
            const auto number = value.get<std::uint64_t>();
            if (number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
                return false;
            }
            output[name] = static_cast<std::int64_t>(number);
        } else if (value.is_number_integer()) {
            output[name] = value.get<std::int64_t>();
        } else if (value.is_number_float()) {
            output[name] = value.get<double>();
        } else if (value.is_string()) {
            output[name] = value.get<std::string>();
        } else {
            return false;
        }
    }
    return true;
}

inline nlohmann::ordered_json write_properties(
    const std::map<std::string, ItemProperty>& properties) {
    auto object = nlohmann::ordered_json::object();
    for (const auto& [name, value] : properties) {
        std::visit([&](const auto& held) { object[name] = held; }, value);
    }
    return object;
}

} // namespace retroforge::core
