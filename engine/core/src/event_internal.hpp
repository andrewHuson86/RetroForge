#pragma once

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

} // namespace retroforge::engine::detail
