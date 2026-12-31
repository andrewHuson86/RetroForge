#pragma once

// Audio commands for gameplay and events, addressed by asset ID.

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/audio.hpp>
#include <retroforge/engine/event_interpreter.hpp>

#include <cstdint>
#include <map>

namespace retroforge::engine {

// Call it from the thread that controls the mixer. The registry and the mixer
// must outlive it; create a new one after AudioSystem::shutdown().
//
// A null mixer means there is no audio device: asset references are still
// checked, then every command succeeds and does nothing (values are not checked).
//
// A missing asset fails with "audio.reference.missing" and an asset of another
// kind with "audio.reference.kind". A failed command changes nothing.
class GameAudio {
public:
    GameAudio(const core::AssetRegistry& registry, AudioProcessor* mixer) noexcept
        : registry_(registry), mixer_(mixer) {}
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;

    // A sound_effect_definition. Every call starts another voice, within the
    // mixer's voice limit. params.loop is rejected.
    [[nodiscard]] core::Result<void> play_sound(const core::AssetId& sound,
                                                const VoiceParams& params = {});
    // A music_definition; also switches from other music. Repeating the current
    // song does not restart it, unless transition.keep_current is set to false.
    [[nodiscard]] core::Result<void> play_music(
        const core::AssetId& music, const MusicTransition& transition = {.keep_current = true});
    // Zero stops at once; otherwise fades out over fade_ms first.
    [[nodiscard]] core::Result<void> stop_music(std::uint32_t fade_ms = 0);

    // As the AudioProcessor functions of the same purpose. Tempo and loop act on
    // the song that is playing (not one still waiting to be switched to).
    [[nodiscard]] core::Result<void> pause_music();
    [[nodiscard]] core::Result<void> resume_music();
    [[nodiscard]] core::Result<void> fade_music(float volume, std::uint32_t ms);
    [[nodiscard]] core::Result<void> set_tempo(float bpm);
    [[nodiscard]] core::Result<void> set_loop(std::uint32_t start, std::uint32_t end);
    [[nodiscard]] core::Result<void> set_bus_volume(AudioBus bus, float volume);
    [[nodiscard]] core::Result<void> set_bus_pan(AudioBus bus, float pan);
    [[nodiscard]] core::Result<void> set_bus_muted(AudioBus bus, bool muted);
    // Replaces every effect of the bus.
    [[nodiscard]] core::Result<void> set_bus_effects(AudioBus bus, const BusEffects& effects);

private:
    const core::AssetRegistry& registry_;
    AudioProcessor* mixer_{};
    std::map<core::AssetId, SongId> songs_; // Loaded on first use.
};

// Gives the audio.* actions their handlers. audio must outlive the interpreter's
// use of them. An action that already has a handler keeps it.
void set_audio_action_handlers(EventInterpreter& events, GameAudio& audio);

} // namespace retroforge::engine
