#pragma once

#include <cstdint>

namespace retroforge::core {

struct Vec2i {
    std::int32_t x{};
    std::int32_t y{};

    friend constexpr bool operator==(Vec2i, Vec2i) = default;
    friend constexpr Vec2i operator+(Vec2i lhs, Vec2i rhs) noexcept {
        return {lhs.x + rhs.x, lhs.y + rhs.y};
    }
    friend constexpr Vec2i operator-(Vec2i lhs, Vec2i rhs) noexcept {
        return {lhs.x - rhs.x, lhs.y - rhs.y};
    }
    friend constexpr Vec2i operator*(Vec2i value, std::int32_t scalar) noexcept {
        return {value.x * scalar, value.y * scalar};
    }
};

struct Vec2f {
    float x{};
    float y{};

    friend constexpr bool operator==(Vec2f, Vec2f) = default;
    friend constexpr Vec2f operator+(Vec2f lhs, Vec2f rhs) noexcept {
        return {lhs.x + rhs.x, lhs.y + rhs.y};
    }
    friend constexpr Vec2f operator-(Vec2f lhs, Vec2f rhs) noexcept {
        return {lhs.x - rhs.x, lhs.y - rhs.y};
    }
    friend constexpr Vec2f operator*(Vec2f value, float scalar) noexcept {
        return {value.x * scalar, value.y * scalar};
    }
};

struct RectI {
    std::int32_t x{};
    std::int32_t y{};
    std::int32_t width{};
    std::int32_t height{};

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return width >= 0 && height >= 0;
    }

    [[nodiscard]] constexpr bool intersects(const RectI& other) const noexcept {
        return is_valid() && other.is_valid() &&
               x < other.x + other.width && x + width > other.x &&
               y < other.y + other.height && y + height > other.y;
    }

    friend constexpr bool operator==(RectI, RectI) = default;
};

struct RectF {
    float x{};
    float y{};
    float width{};
    float height{};

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return width >= 0.0F && height >= 0.0F;
    }

    [[nodiscard]] constexpr bool intersects(const RectF& other) const noexcept {
        return is_valid() && other.is_valid() &&
               x < other.x + other.width && x + width > other.x &&
               y < other.y + other.height && y + height > other.y;
    }

    friend constexpr bool operator==(RectF, RectF) = default;
};

struct BoundingBox {
    Vec2f minimum{};
    Vec2f maximum{};

    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return minimum.x <= maximum.x && minimum.y <= maximum.y;
    }

    [[nodiscard]] constexpr bool intersects(const BoundingBox& other) const noexcept {
        return is_valid() && other.is_valid() &&
               minimum.x < other.maximum.x && maximum.x > other.minimum.x &&
               minimum.y < other.maximum.y && maximum.y > other.minimum.y;
    }

    friend constexpr bool operator==(BoundingBox, BoundingBox) = default;
};

struct Color {
    std::uint8_t red{};
    std::uint8_t green{};
    std::uint8_t blue{};
    std::uint8_t alpha{255};

    friend constexpr bool operator==(Color, Color) = default;
};

} // namespace retroforge::core
