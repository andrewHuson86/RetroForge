#pragma once

#include <cstdint>

// Capability bits, shared by movers and tile definitions.
namespace retroforge::core::movement_capability {
inline constexpr std::uint32_t walk = 1U << 0;
inline constexpr std::uint32_t jump = 1U << 1;
inline constexpr std::uint32_t swim = 1U << 2;
inline constexpr std::uint32_t climb = 1U << 3;
inline constexpr std::uint32_t run = 1U << 4;
inline constexpr std::uint32_t all = walk | jump | swim | climb | run;
} // namespace retroforge::core::movement_capability
