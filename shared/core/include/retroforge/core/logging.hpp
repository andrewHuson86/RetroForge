#pragma once

#include <string_view>

namespace retroforge::core {

enum class LogLevel {
    trace,
    debug,
    info,
    warning,
    error,
    critical
};

class ILogger {
public:
    virtual ~ILogger() = default;

    // Implementations should consume the message during this call and must not
    // retain the string_view unless they first copy its contents.
    virtual void write(LogLevel level, std::string_view message) = 0;
};

} // namespace retroforge::core
