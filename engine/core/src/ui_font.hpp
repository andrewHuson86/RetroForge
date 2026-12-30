#pragma once

#include <cstdint>

namespace retroforge::engine {

// 3x5 glyphs, one octal digit per row from the top, high bit on the left.
// Lower case draws as upper case; other unknown characters draw as '?'.
inline std::uint16_t ui_glyph(char character) noexcept
{
    constexpr std::uint16_t letters[]{
        025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227,
        011152, 055655, 044447, 057755, 065555, 025552, 065644, 025563, 065655,
        034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247};
    constexpr std::uint16_t digits[]{
        075557, 026227, 061247, 061216, 055711, 074616, 034757, 071222, 075757, 075716};

    if (character >= 'a' && character <= 'z') return letters[character - 'a'];
    if (character >= 'A' && character <= 'Z') return letters[character - 'A'];
    if (character >= '0' && character <= '9') return digits[character - '0'];
    switch (character) {
    case ' ': return 0;
    case '.': return 000002;
    case ',': return 000024;
    case ':': return 002020;
    case '!': return 022202;
    case '-': return 000700;
    case '+': return 002720;
    case '/': return 011244;
    case '(': return 012221;
    case ')': return 042224;
    case '%': return 051245;
    case '\'': return 022000;
    case '>': return 042124;
    default: return 061202;
    }
}

} // namespace retroforge::engine
