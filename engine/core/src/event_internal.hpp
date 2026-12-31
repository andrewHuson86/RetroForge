#pragma once

#include <cstdint>
#include <string>

#include <retroforge/engine/event_interpreter.hpp>

namespace retroforge::engine::detail {

inline core::Error event_error(const char* code, const char* message) {
    return {core::ErrorCategory::invalid_argument, code, message};
}

inline core::Result<void> event_reject(const char* code, const char* message) {
    return core::Result<void>::failure(event_error(code, message));
}

inline ActionResult no_value(const core::Result<void>& result) {
    return result ? ActionResult::success(std::nullopt) : ActionResult::failure(result.error());
}

inline ActionResult bad_parameter() {
    return ActionResult::failure(
        event_error("event.parameter", "An action parameter is out of range."));
}

// The schema guarantees the types of parameters that are present.
template <typename Type> const Type& argument(const ActionCall& call, const char* name) {
    return std::get<Type>(call.parameters.at(name));
}

// Bytes of the first count UTF-8 characters.
inline std::size_t prefix(const std::string& text, std::uint64_t count) noexcept {
    std::size_t end = 0;
    for (; end < text.size() && count > 0; --count) {
        do {
            ++end;
        } while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80);
    }
    return end;
}

} // namespace retroforge::engine::detail
