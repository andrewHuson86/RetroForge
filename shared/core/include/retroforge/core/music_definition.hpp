#pragma once

// Editable music data. The engine's sequencer plays it.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// The dependency role naming an instrument used by a track.
inline constexpr std::string_view music_instrument_role = "instrument";

// Every position and length is in ticks. Tempo counts quarter notes a minute.
inline constexpr std::uint32_t music_ticks_per_quarter = 96;
inline constexpr std::uint32_t max_music_ticks = 1U << 24;
inline constexpr std::size_t max_music_patterns = 256;
inline constexpr std::size_t max_music_tracks = 64;
inline constexpr std::size_t max_music_notes = 65536; // After arranging patterns.
inline constexpr float min_music_tempo = 20.0F;
inline constexpr float max_music_tempo = 400.0F;

// A rest is time that no note covers.
struct MusicNote {
    std::uint32_t start{};       // Within the pattern.
    std::uint32_t length{96};    // At least 1; ends within the pattern.
    std::uint32_t note{69};      // MIDI note number, 0 to 127.
    std::uint32_t velocity{100}; // 1 to 127.

    friend bool operator==(const MusicNote&, const MusicNote&) = default;
};

struct MusicPattern {
    std::uint32_t length{384}; // A pattern may be all rest.
    std::vector<MusicNote> notes;

    friend bool operator==(const MusicPattern&, const MusicPattern&) = default;
};

struct PatternPlacement {
    std::uint32_t pattern{}; // Index into MusicData::patterns.
    std::uint32_t start{};   // Within the song.

    friend bool operator==(const PatternPlacement&, const PatternPlacement&) = default;
};

struct MusicTrack {
    std::string name;
    AssetId instrument;
    float volume{1.0F}; // 0 to 1.
    float pan{};        // -1 to 1.
    std::vector<PatternPlacement> arrangement;

    friend bool operator==(const MusicTrack&, const MusicTrack&) = default;
};

struct MusicData {
    float tempo_bpm{120.0F};
    std::uint32_t beats_per_bar{4}; // 1 to 32.
    std::uint32_t beat_unit{4};     // 1, 2, 4, 8 or 16.
    // Playback returns from loop_end to loop_start. Both zero means no loop.
    std::uint32_t loop_start{};
    std::uint32_t loop_end{};
    std::vector<MusicPattern> patterns;
    std::vector<MusicTrack> tracks;

    friend bool operator==(const MusicData&, const MusicData&) = default;
};

// The end of the last placed pattern. Zero when nothing valid is placed.
[[nodiscard]] std::uint32_t music_length(const MusicData& data) noexcept;
[[nodiscard]] Result<void> validate_music(const MusicData& data);

class MusicDefinition final : public AssetDefinition {
public:
    MusicDefinition(AssetMetadata metadata, MusicData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const MusicData& data() const noexcept { return data_; }
    // Each track's instrument must also be an "instrument" dependency.
    [[nodiscard]] Result<void> validate() const;

private:
    MusicData data_;
};

class MusicDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports instrument dependencies that name an asset of another kind.
class MusicReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "music" object.
class JsonMusicDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
