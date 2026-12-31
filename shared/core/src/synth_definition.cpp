#include <retroforge/core/synth_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <array>
#include <limits>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

constexpr std::array<const char*, 5> waveforms{"pulse", "triangle", "sawtooth", "sine", "noise"};

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_synth_data", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

// Written so that NaN fails.
bool within(float value, float low, float high) { return value >= low && value <= high; }

bool read_unsigned(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

bool read_number(const Json& object, const char* key, float& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) return false;
    const auto value = it->get<double>();
    // Larger values cannot be converted to float.
    if (!(value >= -1.0e9 && value <= 1.0e9)) return false;
    output = static_cast<float>(value);
    return true;
}

bool read_instrument(const Json& object, InstrumentData& data) {
    const auto waveform = object.find("waveform");
    if (waveform == object.end() || !waveform->is_string()) return false;
    std::size_t index = 0;
    while (index < waveforms.size() && *waveform != waveforms[index]) ++index;
    if (index == waveforms.size()) return false;
    data.waveform = static_cast<Waveform>(index);
    return read_number(object, "pulse_duty", data.pulse_duty) &&
        read_unsigned(object, "attack_ms", data.attack_ms) &&
        read_unsigned(object, "decay_ms", data.decay_ms) &&
        read_number(object, "sustain", data.sustain) &&
        read_unsigned(object, "release_ms", data.release_ms) &&
        read_number(object, "volume", data.volume) &&
        read_number(object, "tune_cents", data.tune_cents) &&
        read_number(object, "vibrato_hz", data.vibrato_hz) &&
        read_number(object, "vibrato_cents", data.vibrato_cents) &&
        read_unsigned(object, "noise_seed", data.noise_seed);
}

bool read_effect(const Json& object, SoundEffectData& data) {
    return read_unsigned(object, "note", data.note) &&
        read_unsigned(object, "duration_ms", data.duration_ms) &&
        read_number(object, "slide_semitones", data.slide_semitones);
}

// Adds the typed object to the common document.
Result<std::string> write(const AssetDefinition& definition, const char* key, Json object) {
    const auto envelope = JsonAssetDefinitionCodec{definition.kind()}.serialize(definition);
    if (!envelope) return envelope;
    Json document = Json::parse(envelope.value());
    document["asset"][key] = std::move(object);
    return Result<std::string>::success(document.dump(2));
}

template <class Type, class Data>
Result<Definition> read(std::string_view serialized, AssetKind kind, const char* key,
                        bool (*parse)(const Json&, Data&)) {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{kind}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto object = asset.find(key);
    Data data;
    if (object == asset.end() || !object->is_object() || !parse(*object, data)) {
        return Result<Definition>::failure(unreadable("A synth field is missing or invalid."));
    }
    auto definition = std::make_shared<Type>(envelope.value()->metadata(), data);
    if (const auto valid = definition->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(definition));
}

void add(ValidationResult& result, const AssetDefinition& asset, std::string code,
         std::string message, const char* type) {
    ValidationMessage diagnostic;
    diagnostic.code = std::move(code);
    diagnostic.message = std::move(message);
    diagnostic.asset_id = asset.id();
    diagnostic.object_type = type;
    result.add(std::move(diagnostic));
}

} // namespace

Result<void> validate_instrument(const InstrumentData& data) {
    if (static_cast<std::size_t>(data.waveform) >= waveforms.size()) {
        return reject("invalid_waveform", "The waveform is unknown.");
    }
    if (!within(data.pulse_duty, 0.05F, 0.95F)) {
        return reject("invalid_pulse_duty", "Pulse duty must be from 0.05 to 0.95.");
    }
    if (data.attack_ms > max_synth_time_ms || data.decay_ms > max_synth_time_ms ||
        data.release_ms > max_synth_time_ms || !within(data.sustain, 0.0F, 1.0F)) {
        return reject("invalid_envelope",
                      "Envelope times must be at most 10000 ms and sustain from 0 to 1.");
    }
    if (!within(data.volume, 0.0F, 1.0F)) {
        return reject("invalid_volume", "Volume must be from 0 to 1.");
    }
    if (!within(data.tune_cents, -2400.0F, 2400.0F) || !within(data.vibrato_hz, 0.0F, 40.0F) ||
        !within(data.vibrato_cents, 0.0F, 1200.0F)) {
        return reject("invalid_modulation", "Tuning or vibrato is out of range.");
    }
    return Result<void>::success();
}

Result<void> validate_sound_effect(const SoundEffectData& data) {
    if (data.note > 127 || data.duration_ms == 0 || data.duration_ms > max_synth_time_ms ||
        !within(data.slide_semitones, -48.0F, 48.0F)) {
        return reject("invalid_sound_effect",
                      "Note, duration or slide of the sound effect is out of range.");
    }
    return Result<void>::success();
}

Result<void> InstrumentDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::instrument_definition) {
        return reject("invalid_asset_kind",
                      "An instrument must have the instrument_definition kind.");
    }
    return validate_instrument(data_);
}

std::optional<AssetId> SoundEffectDefinition::instrument_id() const {
    for (const auto& dependency : metadata().dependencies) {
        if (dependency.role == sound_instrument_role) return dependency.asset_id;
    }
    return std::nullopt;
}

Result<void> SoundEffectDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::sound_effect_definition) {
        return reject("invalid_asset_kind",
                      "A sound effect must have the sound_effect_definition kind.");
    }
    std::size_t instruments = 0;
    for (const auto& dependency : metadata().dependencies) {
        if (dependency.role == sound_instrument_role) ++instruments;
    }
    if (instruments != 1) {
        return reject("invalid_instrument", "A sound effect needs exactly one instrument.");
    }
    return validate_sound_effect(data_);
}

ValidationResult SynthDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    if (!asset.metadata().validate()) return result;
    if (const auto* instrument = dynamic_cast<const InstrumentDefinition*>(&asset)) {
        if (const auto valid = instrument->validate(); !valid) {
            add(result, asset, "asset.instrument." + valid.error().code, valid.error().message,
                "InstrumentDefinition");
        }
    } else if (const auto* effect = dynamic_cast<const SoundEffectDefinition*>(&asset)) {
        if (const auto valid = effect->validate(); !valid) {
            add(result, asset, "asset.sound_effect." + valid.error().code, valid.error().message,
                "SoundEffectDefinition");
        }
    }
    return result;
}

ValidationResult SoundEffectReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(),
              [](const auto& lhs, const auto& rhs) { return lhs->id() < rhs->id(); });
    for (const auto& asset : assets) {
        const auto* effect = dynamic_cast<const SoundEffectDefinition*>(asset.get());
        if (effect == nullptr) continue;
        const auto id = effect->instrument_id();
        if (!id) continue;
        const auto found = registry.find(*id);
        if (found && found.value()->kind() != AssetKind::instrument_definition) {
            add(result, *asset, "asset.sound_effect.wrong_instrument_kind",
                "The instrument dependency is not an instrument.", "SoundEffectDefinition");
        }
    }
    return result;
}

AssetKind JsonInstrumentDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::instrument_definition;
}

Result<std::string> JsonInstrumentDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* instrument = dynamic_cast<const InstrumentDefinition*>(&definition);
    if (instrument == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not an instrument."));
    }
    if (const auto valid = instrument->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto& data = instrument->data();
    return write(definition, "instrument",
                 {{"waveform", waveforms[static_cast<std::size_t>(data.waveform)]},
                  {"pulse_duty", data.pulse_duty},
                  {"attack_ms", data.attack_ms},
                  {"decay_ms", data.decay_ms},
                  {"sustain", data.sustain},
                  {"release_ms", data.release_ms},
                  {"volume", data.volume},
                  {"tune_cents", data.tune_cents},
                  {"vibrato_hz", data.vibrato_hz},
                  {"vibrato_cents", data.vibrato_cents},
                  {"noise_seed", data.noise_seed}});
}

Result<Definition> JsonInstrumentDefinitionCodec::deserialize(std::string_view serialized) const {
    return read<InstrumentDefinition>(serialized, supported_kind(), "instrument",
                                      &read_instrument);
}

AssetKind JsonSoundEffectDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::sound_effect_definition;
}

Result<std::string> JsonSoundEffectDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* effect = dynamic_cast<const SoundEffectDefinition*>(&definition);
    if (effect == nullptr) {
        return Result<std::string>::failure(unreadable("The asset is not a sound effect."));
    }
    if (const auto valid = effect->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto& data = effect->data();
    return write(definition, "sound_effect",
                 {{"note", data.note},
                  {"duration_ms", data.duration_ms},
                  {"slide_semitones", data.slide_semitones}});
}

Result<Definition> JsonSoundEffectDefinitionCodec::deserialize(
    std::string_view serialized) const {
    return read<SoundEffectDefinition>(serialized, supported_kind(), "sound_effect",
                                       &read_effect);
}

} // namespace retroforge::core
