#include <retroforge/engine/game_audio.hpp>

#include "event_internal.hpp"

#include <limits>
#include <memory>
#include <optional>
#include <string>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;
using detail::argument;
using detail::bad_parameter;
using detail::no_value;

template <typename Definition>
core::Result<std::shared_ptr<const Definition>> referenced(const core::AssetRegistry& registry,
                                                           const core::AssetId& id)
{
    using Found = core::Result<std::shared_ptr<const Definition>>;
    const auto asset = registry.find(id);
    if (!asset) {
        return Found::failure({core::ErrorCategory::not_found, "audio.reference.missing",
                               "A referenced audio asset does not exist."});
    }
    auto definition = std::dynamic_pointer_cast<const Definition>(asset.value());
    if (!definition) {
        return Found::failure({core::ErrorCategory::invalid_argument, "audio.reference.kind",
                               "A referenced asset is of the wrong kind for this audio use."});
    }
    if (const auto valid = definition->validate(); !valid) return Found::failure(valid.error());
    return Found::success(std::move(definition));
}

} // namespace

core::Result<void> GameAudio::play_sound(const core::AssetId& sound, const VoiceParams& params)
{
    const auto effect = referenced<core::SoundEffectDefinition>(registry_, sound);
    if (!effect) return Done::failure(effect.error());
    // validate() guarantees the dependency.
    const auto instrument = referenced<core::InstrumentDefinition>(
        registry_, *effect.value()->instrument_id());
    if (!instrument) return Done::failure(instrument.error());
    if (!mixer_) return Done::success();
    const auto played = mixer_->play_note(instrument.value()->data(),
                                          effect_note(effect.value()->data()), params);
    return played ? Done::success() : Done::failure(played.error());
}

core::Result<void> GameAudio::play_music(const core::AssetId& music,
                                         const MusicTransition& transition)
{
    const auto definition = referenced<core::MusicDefinition>(registry_, music);
    if (!definition) return Done::failure(definition.error());
    std::vector<core::InstrumentData> instruments;
    for (const auto& track : definition.value()->data().tracks) {
        const auto instrument =
            referenced<core::InstrumentDefinition>(registry_, track.instrument);
        if (!instrument) return Done::failure(instrument.error());
        instruments.push_back(instrument.value()->data());
    }
    if (!mixer_) return Done::success();
    auto song = songs_.find(music);
    if (song == songs_.end()) {
        const auto loaded = mixer_->load_song(definition.value()->data(), instruments);
        if (!loaded) return Done::failure(loaded.error());
        song = songs_.emplace(music, loaded.value()).first;
    }
    return mixer_->switch_music(song->second, transition);
}

core::Result<void> GameAudio::stop_music(std::uint32_t fade_ms)
{
    if (!mixer_) return Done::success();
    return fade_ms == 0 ? mixer_->stop_music() : mixer_->fade_out_music(fade_ms);
}

core::Result<void> GameAudio::pause_music()
{
    return mixer_ ? mixer_->pause_music() : Done::success();
}

core::Result<void> GameAudio::resume_music()
{
    return mixer_ ? mixer_->resume_music() : Done::success();
}

core::Result<void> GameAudio::fade_music(float volume, std::uint32_t ms)
{
    return mixer_ ? mixer_->fade_music(volume, ms) : Done::success();
}

core::Result<void> GameAudio::set_tempo(float bpm)
{
    return mixer_ ? mixer_->set_music_tempo(bpm) : Done::success();
}

core::Result<void> GameAudio::set_loop(std::uint32_t start, std::uint32_t end)
{
    return mixer_ ? mixer_->set_music_loop(start, end) : Done::success();
}

core::Result<void> GameAudio::set_bus_volume(AudioBus bus, float volume)
{
    return mixer_ ? mixer_->set_bus_volume(bus, volume) : Done::success();
}

core::Result<void> GameAudio::set_bus_pan(AudioBus bus, float pan)
{
    return mixer_ ? mixer_->set_bus_pan(bus, pan) : Done::success();
}

core::Result<void> GameAudio::set_bus_muted(AudioBus bus, bool muted)
{
    return mixer_ ? mixer_->set_bus_muted(bus, muted) : Done::success();
}

core::Result<void> GameAudio::set_bus_effects(AudioBus bus, const BusEffects& effects)
{
    return mixer_ ? mixer_->set_bus_effects(bus, effects) : Done::success();
}

namespace {

// Absent parameters keep the given default.
float real(const ActionCall& call, const char* name, float fallback = 0.0F)
{
    return call.parameters.contains(name)
        ? static_cast<float>(argument<double>(call, name)) : fallback;
}

// Empty if the value is negative or too large. Absent means fallback.
std::optional<std::uint32_t> unsigned_value(const ActionCall& call, const char* name,
                                            std::uint32_t fallback = 0)
{
    if (!call.parameters.contains(name)) return fallback;
    const auto value = argument<std::int64_t>(call, name);
    if (value < 0 || value > std::numeric_limits<std::int32_t>::max()) return std::nullopt;
    return static_cast<std::uint32_t>(value);
}

std::optional<AudioBus> bus_of(const ActionCall& call)
{
    const auto& name = argument<std::string>(call, "bus");
    if (name == "music") return AudioBus::music;
    if (name == "effects") return AudioBus::effects;
    if (name == "ambience") return AudioBus::ambience;
    if (name == "ui") return AudioBus::ui;
    return std::nullopt;
}

} // namespace

void set_audio_action_handlers(EventInterpreter& events, GameAudio& audio)
{
    const auto add = [&events](const char* type, ActionHandler handler) {
        // An action that already has a handler keeps it.
        static_cast<void>(events.set_handler(type, std::move(handler)));
    };

    add("audio.play_sound", [&audio](const ActionCall& call) {
        VoiceParams params;
        params.volume = real(call, "volume", params.volume);
        params.pan = real(call, "pan", params.pan);
        return no_value(
            audio.play_sound(argument<core::AssetId>(call, "sound"), params));
    });
    add("audio.play_music", [&audio](const ActionCall& call) {
        MusicTransition transition{.keep_current = true};
        if (call.parameters.contains("sync")) {
            const auto& sync = argument<std::string>(call, "sync");
            if (sync == "bar") transition.sync = MusicSync::bar;
            else if (sync == "loop_end") transition.sync = MusicSync::loop_end;
            else if (sync != "immediate") return bad_parameter();
        }
        const auto fade = unsigned_value(call, "fade_ms");
        if (!fade) return bad_parameter();
        transition.fade_ms = *fade;
        if (call.parameters.contains("restart")) {
            transition.keep_current = !argument<bool>(call, "restart");
        }
        return no_value(
            audio.play_music(argument<core::AssetId>(call, "music"), transition));
    });
    add("audio.stop_music", [&audio](const ActionCall& call) {
        const auto fade = unsigned_value(call, "fade_ms");
        return fade ? no_value(audio.stop_music(*fade)) : bad_parameter();
    });
    add("audio.pause_music",
        [&audio](const ActionCall&) { return no_value(audio.pause_music()); });
    add("audio.resume_music",
        [&audio](const ActionCall&) { return no_value(audio.resume_music()); });
    add("audio.fade_music", [&audio](const ActionCall& call) {
        const auto duration = unsigned_value(call, "duration_ms");
        return duration ? no_value(audio.fade_music(real(call, "volume"), *duration))
                        : bad_parameter();
    });
    add("audio.set_tempo", [&audio](const ActionCall& call) {
        return no_value(audio.set_tempo(real(call, "bpm")));
    });
    add("audio.set_loop", [&audio](const ActionCall& call) {
        const auto start = unsigned_value(call, "start");
        const auto end = unsigned_value(call, "end");
        return start && end ? no_value(audio.set_loop(*start, *end)) : bad_parameter();
    });
    add("audio.set_bus_volume", [&audio](const ActionCall& call) {
        const auto bus = bus_of(call);
        return bus ? no_value(audio.set_bus_volume(*bus, real(call, "volume")))
                   : bad_parameter();
    });
    add("audio.set_bus_pan", [&audio](const ActionCall& call) {
        const auto bus = bus_of(call);
        return bus ? no_value(audio.set_bus_pan(*bus, real(call, "pan"))) : bad_parameter();
    });
    add("audio.set_bus_muted", [&audio](const ActionCall& call) {
        const auto bus = bus_of(call);
        return bus ? no_value(audio.set_bus_muted(*bus, argument<bool>(call, "muted")))
                   : bad_parameter();
    });
    add("audio.set_effects", [&audio](const ActionCall& call) {
        const auto bus = bus_of(call);
        BusEffects effects;
        const auto bits = unsigned_value(call, "bits");
        const auto downsample = unsigned_value(call, "downsample", 1);
        if (!bus || !bits || !downsample) return bad_parameter();
        effects.bits = static_cast<int>(*bits);
        effects.downsample = static_cast<int>(*downsample);
        effects.drive = real(call, "drive", effects.drive);
        effects.lowpass_hz = real(call, "lowpass_hz", effects.lowpass_hz);
        effects.highpass_hz = real(call, "highpass_hz", effects.highpass_hz);
        effects.delay_ms = real(call, "delay_ms", effects.delay_ms);
        effects.delay_feedback = real(call, "delay_feedback", effects.delay_feedback);
        effects.delay_mix = real(call, "delay_mix", effects.delay_mix);
        effects.reverb_size = real(call, "reverb_size", effects.reverb_size);
        effects.reverb_mix = real(call, "reverb_mix", effects.reverb_mix);
        return no_value(audio.set_bus_effects(*bus, effects));
    });
}

} // namespace retroforge::engine
