#pragma once

#include <cstdint>

namespace retroforge::core {

// What a spell or usable item is used on.
enum class UseTarget : std::uint8_t {
    self,      // The user.
    character, // A character, the user included; attacks use this.
    object     // A world object.
};

} // namespace retroforge::core
