#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include <retroforge/core/result.hpp>

namespace retroforge::core {

struct AssetId {
    std::array<std::uint8_t, 16> bytes{};

    [[nodiscard]] static Result<AssetId> generate();
    [[nodiscard]] static Result<AssetId> parse(std::string_view text);
    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] bool is_null() const noexcept;
    friend bool operator==(const AssetId&, const AssetId&) = default;
    friend auto operator<=>(const AssetId&, const AssetId&) = default;
};

struct EntityId {
    std::uint64_t value{};

    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return value != 0;
    }

    friend bool operator==(const EntityId&, const EntityId&) = default;
    friend auto operator<=>(const EntityId&, const EntityId&) = default;
};

struct VersionId {
    std::uint32_t major{};
    std::uint32_t minor{};
    std::uint32_t patch{};

    friend bool operator==(const VersionId&, const VersionId&) = default;
    friend auto operator<=>(const VersionId&, const VersionId&) = default;
};

} // namespace retroforge::core

template <>
struct std::hash<retroforge::core::AssetId> {
    [[nodiscard]] std::size_t operator()(const retroforge::core::AssetId& id) const noexcept;
};

template <>
struct std::hash<retroforge::core::EntityId> {
    [[nodiscard]] std::size_t operator()(retroforge::core::EntityId id) const noexcept {
        return std::hash<std::uint64_t>{}(id.value);
    }
};

template <>
struct std::hash<retroforge::core::VersionId> {
    [[nodiscard]] std::size_t operator()(retroforge::core::VersionId version) const noexcept;
};
