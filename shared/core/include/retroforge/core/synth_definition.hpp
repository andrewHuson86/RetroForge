#pragma once

// Instrument and sound-effect data. The engine synthesizes them.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// The dependency role naming the instrument of a sound effect.
inline constexpr std::string_view sound_instrument_role = "instrument";

inline constexpr std::uint32_t max_synth_time_ms = 10000;

enum class Waveform : std::uint8_t { pulse, triangle, sawtooth, sine, noise };

// Plain values only: the engine copies it to the audio thread.
struct InstrumentData {
    Waveform waveform{Waveform::pulse};
    float pulse_duty{0.5F};        // 0.05 to 0.95; 0.5 is a square wave.
    std::uint32_t attack_ms{5};    // Envelope times are 0 to max_synth_time_ms.
    std::uint32_t decay_ms{50};
    float sustain{0.7F};           // 0 to 1.
    std::uint32_t release_ms{100};
    float volume{0.5F};            // 0 to 1.
    float tune_cents{};            // -2400 to 2400.
    float vibrato_hz{};            // 0 to 40.
    float vibrato_cents{};         // 0 to 1200.
    std::uint32_t noise_seed{1};   // The same seed gives the same noise.

    friend bool operator==(const InstrumentData&, const InstrumentData&) = default;
};

struct SoundEffectData {
    std::uint32_t note{69};         // MIDI note number, 0 to 127; 69 is A4 (440 Hz).
    std::uint32_t duration_ms{150}; // 1 to max_synth_time_ms, before the release.
    float slide_semitones{};        // -48 to 48, reached at the end of duration_ms.

    friend bool operator==(const SoundEffectData&, const SoundEffectData&) = default;
};

[[nodiscard]] Result<void> validate_instrument(const InstrumentData& data);
[[nodiscard]] Result<void> validate_sound_effect(const SoundEffectData& data);

class InstrumentDefinition final : public AssetDefinition {
public:
    InstrumentDefinition(AssetMetadata metadata, InstrumentData data)
        : AssetDefinition(std::move(metadata)), data_(data) {}

    [[nodiscard]] const InstrumentData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    InstrumentData data_;
};

class SoundEffectDefinition final : public AssetDefinition {
public:
    SoundEffectDefinition(AssetMetadata metadata, SoundEffectData data)
        : AssetDefinition(std::move(metadata)), data_(data) {}

    [[nodiscard]] const SoundEffectData& data() const noexcept { return data_; }
    [[nodiscard]] std::optional<AssetId> instrument_id() const;
    // Needs exactly one instrument dependency.
    [[nodiscard]] Result<void> validate() const;

private:
    SoundEffectData data_;
};

// Reports validate() of instruments and sound effects.
class SynthDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports instrument dependencies that name an asset of another kind. Assets
// that do not exist are left to AssetDependencyGraphValidator.
class SoundEffectReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "instrument" object.
class JsonInstrumentDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

// The common asset document with an added "sound_effect" object.
class JsonSoundEffectDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
