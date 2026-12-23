#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace retroforge::core {

enum class ErrorCategory {
    invalid_argument,
    not_found,
    already_exists,
    permission_denied,
    io,
    serialization,
    internal
};

struct Error {
    ErrorCategory category{ErrorCategory::internal};
    std::string code;
    std::string message;

    friend bool operator==(const Error&, const Error&) = default;
};

template <typename T>
class [[nodiscard]] Result {
public:
    static Result success(T value) {
        return Result(std::in_place_index<0>, std::move(value));
    }

    static Result failure(Error error) {
        return Result(std::in_place_index<1>, std::move(error));
    }

    [[nodiscard]] bool has_value() const noexcept {
        return storage_.index() == 0;
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return has_value();
    }

    [[nodiscard]] T& value() & {
        if (!has_value()) {
            throw std::logic_error("Result does not contain a value");
        }
        return std::get<0>(storage_);
    }

    [[nodiscard]] const T& value() const& {
        if (!has_value()) {
            throw std::logic_error("Result does not contain a value");
        }
        return std::get<0>(storage_);
    }

    [[nodiscard]] T&& value() && {
        if (!has_value()) {
            throw std::logic_error("Result does not contain a value");
        }
        return std::move(std::get<0>(storage_));
    }

    [[nodiscard]] Error& error() & {
        if (has_value()) {
            throw std::logic_error("Result contains a value, not an error");
        }
        return std::get<1>(storage_);
    }

    [[nodiscard]] const Error& error() const& {
        if (has_value()) {
            throw std::logic_error("Result contains a value, not an error");
        }
        return std::get<1>(storage_);
    }

private:
    template <std::size_t Index, typename Value>
    explicit Result(std::in_place_index_t<Index> tag, Value&& value)
        : storage_(tag, std::forward<Value>(value)) {}

    std::variant<T, Error> storage_;
};

template <>
class [[nodiscard]] Result<void> {
public:
    [[nodiscard]] static Result success() {
        return Result{};
    }

    [[nodiscard]] static Result failure(Error error) {
        Result result;
        result.error_ = std::move(error);
        return result;
    }

    [[nodiscard]] bool has_value() const noexcept {
        return !error_.has_value();
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return has_value();
    }

    [[nodiscard]] const Error& error() const& {
        if (has_value()) {
            throw std::logic_error("Result contains success, not an error");
        }
        return *error_;
    }

private:
    Result() = default;
    std::optional<Error> error_;
};

} // namespace retroforge::core
