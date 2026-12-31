#pragma once

// Sequenced music. AudioProcessor plays it on the audio thread.

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/music_definition.hpp>
#include <retroforge/core/synth_definition.hpp>

#include <cstdint>
#include <vector>

namespace retroforge::engine {

// Ids are never reused by one AudioSystem. Zero is invalid.
struct SongId {
    std::uint64_t value{};
    friend bool operator==(const SongId&, const SongId&) = default;
};

enum class MusicState : std::uint8_t { stopped, playing, paused };

// One note of the arranged song.
struct SongNote {
    std::uint32_t start{};
    std::uint32_t end{};
    std::uint32_t track{};
    float frequency{};
    float volume{}; // Track volume scaled by velocity.
};

// The playback form of MusicData. It does not change once built.
struct Song {
    float tempo_bpm{};
    std::uint32_t length{};
    std::uint32_t loop_start{};
    std::uint32_t loop_end{}; // Zero without a loop.
    std::vector<core::InstrumentData> instruments; // One per track.
    std::vector<float> pans;                       // One per track.
    std::vector<SongNote> notes;                   // Ordered by start.
};

// The instrument of each track, in track order. Fails for invalid music and for
// an instrument that is missing or is another kind of asset.
[[nodiscard]] core::Result<std::vector<core::InstrumentData>> music_instruments(
    const core::MusicDefinition& music, const core::AssetRegistry& registry);

} // namespace retroforge::engine
