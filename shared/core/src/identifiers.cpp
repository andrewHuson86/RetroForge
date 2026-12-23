#include <retroforge/core/identifiers.hpp>

#include <array>
#include <exception>
#include <iomanip>
#include <random>
#include <sstream>

namespace retroforge::core {
namespace {

[[nodiscard]] int hex_value(char character) noexcept {
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'a' && character <= 'f') return character - 'a' + 10;
    if (character >= 'A' && character <= 'F') return character - 'A' + 10;
    return -1;
}

} // namespace

Result<AssetId> AssetId::generate() {
    try {
        std::random_device source;
        AssetId id;
        for (auto& byte : id.bytes) {
            byte = static_cast<std::uint8_t>(source() & 0xffU);
        }

        // RFC 4122 UUID version 4 and variant bits.
        id.bytes[6] = static_cast<std::uint8_t>((id.bytes[6] & 0x0fU) | 0x40U);
        id.bytes[8] = static_cast<std::uint8_t>((id.bytes[8] & 0x3fU) | 0x80U);
        return Result<AssetId>::success(id);
    } catch (const std::exception& exception) {
        return Result<AssetId>::failure(
            {ErrorCategory::internal, "asset_id_generation_failed", exception.what()});
    }
}

Result<AssetId> AssetId::parse(std::string_view text) {
    if (text.size() != 36 || text[8] != '-' || text[13] != '-' ||
        text[18] != '-' || text[23] != '-') {
        return Result<AssetId>::failure(
            {ErrorCategory::invalid_argument, "invalid_asset_id_format",
             "Asset ID must use the 8-4-4-4-12 hexadecimal UUID format."});
    }

    AssetId id;
    std::size_t byte_index = 0;
    int high_nibble = -1;

    for (const char character : text) {
        if (character == '-') continue;
        const int value = hex_value(character);
        if (value < 0) {
            return Result<AssetId>::failure(
                {ErrorCategory::invalid_argument, "invalid_asset_id_character",
                 "Asset ID contains a non-hexadecimal character."});
        }

        if (high_nibble < 0) {
            high_nibble = value;
        } else {
            id.bytes[byte_index++] =
                static_cast<std::uint8_t>((high_nibble << 4) | value);
            high_nibble = -1;
        }
    }

    return Result<AssetId>::success(id);
}

std::string AssetId::to_string() const {
    std::ostringstream stream;
    stream << std::hex << std::setfill('0');
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        stream << std::setw(2) << static_cast<unsigned int>(bytes[index]);
        if (index == 3 || index == 5 || index == 7 || index == 9) {
            stream << '-';
        }
    }
    return stream.str();
}

bool AssetId::is_null() const noexcept {
    for (const auto byte : bytes) {
        if (byte != 0) return false;
    }
    return true;
}

} // namespace retroforge::core

std::size_t std::hash<retroforge::core::AssetId>::operator()(
    const retroforge::core::AssetId& id) const noexcept {
    std::size_t seed = 0;
    for (const auto byte : id.bytes) {
        seed ^= std::hash<std::uint8_t>{}(byte) + 0x9e3779b9U +
                (seed << 6U) + (seed >> 2U);
    }
    return seed;
}

std::size_t std::hash<retroforge::core::VersionId>::operator()(
    retroforge::core::VersionId version) const noexcept {
    std::size_t seed = std::hash<std::uint32_t>{}(version.major);
    seed ^= std::hash<std::uint32_t>{}(version.minor) + 0x9e3779b9U +
            (seed << 6U) + (seed >> 2U);
    seed ^= std::hash<std::uint32_t>{}(version.patch) + 0x9e3779b9U +
            (seed << 6U) + (seed >> 2U);
    return seed;
}
