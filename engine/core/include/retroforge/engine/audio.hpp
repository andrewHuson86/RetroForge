#pragma once

#include <retroforge/core/result.hpp>
#include <retroforge/engine/audio_effects.hpp>
#include <retroforge/engine/sequencer.hpp>
#include <retroforge/engine/synth.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace retroforge::engine {

// Samples are interleaved 32-bit floats in [-1, 1].
struct AudioFormat {
    int sample_rate{48000};
    int channels{2};

    friend bool operator==(const AudioFormat&, const AudioFormat&) = default;
};

struct AudioConfig {
    // Zero asks the backend for the device's own value.
    int sample_rate{};
    int channels{};
    // Commands that can wait for the next audio block.
    std::size_t command_capacity{64};
    std::size_t max_voices{32}; // 1 to 256.
};

// Processed sample data, ready to play: interleaved floats in [-1, 1].
struct AudioSample {
    int sample_rate{48000}; // 8000 to 192000; resampled to the output rate.
    int channels{1};        // 1 or 2.
    std::vector<float> data;
};

// Ids are never reused by one AudioSystem. Zero is invalid.
struct SampleId {
    std::uint64_t value{};
    friend bool operator==(const SampleId&, const SampleId&) = default;
};
struct VoiceId {
    std::uint64_t value{};
    friend bool operator==(const VoiceId&, const VoiceId&) = default;
};

enum class AudioBus { music, effects, ambience, ui };
inline constexpr std::size_t audio_bus_count = 4;

struct VoiceParams {
    AudioBus bus{AudioBus::effects};
    float volume{1.0F}; // 0 to 1.
    float pan{};        // -1 (left) to 1 (right). Ignored by mono output.
    // When every voice is busy, a new sound replaces the lowest-priority voice
    // (the oldest of those), unless that one has a higher priority than it.
    int priority{};
    bool loop{}; // Repeats the whole sample.
};

enum class AudioCommandType { start_test_tone, stop_test_tone };

struct AudioCommand {
    AudioCommandType type{AudioCommandType::stop_test_tone};
    float frequency{440.0F}; // Hz, below half the sample rate.
    float amplitude{0.2F};   // 0 to 1.
};

// Produces audio on the backend's real-time thread.
class AudioSource {
public:
    virtual ~AudioSource() = default;
    // Fills whole frames. Must not block, allocate, log or do file I/O.
    virtual void render(std::span<float> samples) noexcept = 0;
};

// A platform audio device.
class AudioBackend {
public:
    virtual ~AudioBackend() = default;
    // Chooses the format. A zero request field means the device's own value.
    // No audio is pulled until start().
    [[nodiscard]] virtual core::Result<AudioFormat> open(AudioFormat requested) = 0;
    // The source must stay alive until close() returns.
    [[nodiscard]] virtual core::Result<void> start(AudioSource& source) = 0;
    // Once this returns, the source is not called again. Safe to repeat.
    virtual void close() noexcept = 0;
};

[[nodiscard]] std::unique_ptr<AudioBackend> make_sdl_audio_backend();

// Mixer and real-time state, fed by a bounded single-producer, single-consumer
// queue. One thread may call the control functions while one other calls
// render(). Control calls never wait; they take effect at the next block.
// Samples are only ever freed by the control thread.
class AudioProcessor final : public AudioSource {
public:
    // The arguments must already be valid; AudioSystem checks them.
    // Sample and voice ids start above last_id.
    AudioProcessor(AudioFormat format, std::size_t command_capacity,
                   std::size_t max_voices = 32, std::uint64_t last_id = 0);

    // Test tone commands. The tone bypasses the buses and master volume.
    [[nodiscard]] core::Result<void> submit(const AudioCommand& command);

    [[nodiscard]] core::Result<SampleId> load_sample(AudioSample sample);
    // Stops the sample's voices. The data is freed by a later control call,
    // once render() no longer uses it. On failure nothing changes.
    [[nodiscard]] core::Result<void> unload_sample(SampleId id);
    // Loaded samples plus those still waiting to be freed.
    [[nodiscard]] std::size_t resident_samples() noexcept;

    // Success means queued: a full mixer may still reject the voice.
    [[nodiscard]] core::Result<VoiceId> play(SampleId sample, const VoiceParams& params = {});
    // Synthesizes a note on a voice, without a sample. It ends by itself, so
    // params.loop is rejected. Success means queued, as for play().
    [[nodiscard]] core::Result<VoiceId> play_note(const core::InstrumentData& instrument,
                                                  const SynthNote& note,
                                                  const VoiceParams& params = {});
    // Commands for a voice that has ended are ignored.
    [[nodiscard]] core::Result<void> stop(VoiceId voice);
    [[nodiscard]] core::Result<void> pause(VoiceId voice);
    [[nodiscard]] core::Result<void> resume(VoiceId voice);
    [[nodiscard]] core::Result<void> restart(VoiceId voice); // Stays paused if paused.
    [[nodiscard]] core::Result<void> set_voice_volume(VoiceId voice, float volume);
    [[nodiscard]] core::Result<void> set_voice_pan(VoiceId voice, float pan);
    // Speed and pitch together, 0.25 to 4.
    [[nodiscard]] core::Result<void> set_voice_rate(VoiceId voice, float rate);
    [[nodiscard]] core::Result<void> stop_all();
    // Replaces all effects of a bus. Changes are not ramped. Tails keep sounding
    // after the voices end; the bus mute and master volume also apply to them.
    [[nodiscard]] core::Result<void> set_bus_effects(AudioBus bus, const BusEffects& effects);

    [[nodiscard]] core::Result<void> set_bus_volume(AudioBus bus, float volume);
    [[nodiscard]] core::Result<void> set_bus_pan(AudioBus bus, float pan);
    [[nodiscard]] core::Result<void> set_bus_muted(AudioBus bus, bool muted);
    [[nodiscard]] core::Result<void> set_master_volume(float volume);

    // Music. instruments holds one entry per track; both are copied.
    [[nodiscard]] core::Result<SongId> load_song(
        const core::MusicData& music, std::span<const core::InstrumentData> instruments);
    // Stops the song if it is playing. Freed like a sample.
    [[nodiscard]] core::Result<void> unload_song(SongId id);
    // Loaded songs plus those still waiting to be freed.
    [[nodiscard]] std::size_t resident_songs() noexcept;
    // Starts from the beginning at the song's tempo, replacing any music, even
    // the same song. Notes use mixer voices on the music bus at this priority.
    [[nodiscard]] core::Result<void> play_music(SongId id, int priority = 1);
    // These three do nothing when there is no music to act on.
    [[nodiscard]] core::Result<void> pause_music();
    [[nodiscard]] core::Result<void> resume_music();
    [[nodiscard]] core::Result<void> stop_music();
    // 20 to 400. Pitch is unchanged. Lasts until the next play_music().
    [[nodiscard]] core::Result<void> set_music_tempo(float bpm);

    // Changes to another song, from its start. A new request replaces one that is
    // still waiting. With no music playing or paused it starts at once; a paused
    // song holds a bar or loop_end request until it resumes. A crossfade from
    // paused music is a cut. A switch during a crossfade cuts the oldest song.
    [[nodiscard]] core::Result<void> switch_music(SongId id, const MusicTransition& transition);
    // Drops a waiting switch. A crossfade that has begun is not undone.
    [[nodiscard]] core::Result<void> cancel_music_transition();
    // Music volume from 0 to 1, reached over 0 to 60000 ms.
    [[nodiscard]] core::Result<void> fade_music(float volume, std::uint32_t ms);
    // Fades and then stops. Drops a waiting switch.
    [[nodiscard]] core::Result<void> fade_out_music(std::uint32_t ms);
    // These last until another song starts. Rate (0.25 to 4) changes speed and
    // pitch together; pitch (-24 to 24 semitones) leaves speed alone.
    [[nodiscard]] core::Result<void> set_music_rate(float rate);
    [[nodiscard]] core::Result<void> set_music_pitch(float semitones);
    // Ticks; both zero removes the loop. A region that ends beyond the playing
    // song is ignored. If the position is at or past the new end, it jumps to start.
    [[nodiscard]] core::Result<void> set_music_loop(std::uint32_t start, std::uint32_t end);
    [[nodiscard]] bool music_transition_pending() const noexcept;
    // As of the last rendered block. The position is in ticks.
    [[nodiscard]] MusicState music_state() const noexcept;
    [[nodiscard]] std::uint32_t music_position() const noexcept;

    void render(std::span<float> samples) noexcept override;

    // As of the last rendered block. Paused voices are active.
    [[nodiscard]] bool voice_active(VoiceId voice) const noexcept;
    [[nodiscard]] std::size_t active_voices() const noexcept;
    [[nodiscard]] std::uint64_t rejected_voices() const noexcept;
    [[nodiscard]] std::uint64_t frames_rendered() const noexcept;
    [[nodiscard]] std::uint64_t last_id() const noexcept;

private:
    enum class Op {
        tone_on, tone_off, play, stop, pause, resume, restart, voice_volume, voice_pan,
        stop_all, unload, bus_volume, bus_pan, bus_mute, master_volume,
        play_music, pause_music, resume_music, stop_music, music_tempo, unload_song,
        cancel_transition, music_fade, music_fade_out, music_rate, music_pitch, music_loop,
        voice_rate, bus_effects
    };
    struct Message {
        Op op{};
        std::uint64_t voice{};
        const AudioSample* sample{};
        VoiceParams params{}; // Also carries bus, volume and pan changes.
        float frequency{};
        core::InstrumentData instrument{}; // A play message without a sample.
        SynthNote note{};
        const Song* song{};
        MusicTransition transition{};
        BusEffects effects{};
        float amount{};        // Fade volume, rate or semitones.
        std::uint32_t start{}; // Fade milliseconds or loop start.
        std::uint32_t end{};   // Loop end.
    };
    struct Voice {
        std::uint64_t id{}; // Zero while free.
        const AudioSample* sample{};
        VoiceParams params{};
        double position{}; // In sample frames.
        bool paused{};
        SynthVoice synth{}; // Used while sample is null.
        std::uint64_t order{}; // Lower started earlier.
        std::size_t deck{}; // 1 or 2 for music, else 0.
        float rate{1.0F};
        bool released{};
        std::uint32_t off_tick{};
    };
    struct StoredSong {
        std::uint64_t id{};
        std::unique_ptr<const Song> song;
        std::uint64_t free_after{}; // Zero while loaded.
    };
    // A linear gain change, counted in frames so that it ends exactly.
    struct Ramp {
        float from{1.0F};
        float to{1.0F};
        std::uint64_t done{};
        std::uint64_t length{};
        [[nodiscard]] float at(std::size_t offset) const noexcept;
    };
    // Render thread only. Time is measured from an anchor, which moves on a
    // tempo change or loop, so rounding errors do not add up.
    struct Transport {
        const Song* song{};
        MusicState state{MusicState::stopped};
        double anchor{};          // In ticks.
        std::uint64_t elapsed{};  // Frames since the anchor.
        double frames_per_tick{};
        std::size_t next{};       // The next note to start.
        std::uint32_t position{}; // Kept while stopped.
        int priority{};
        float tempo{};
        float rate{1.0F};
        float semitones{};
        std::uint32_t loop_start{};
        std::uint32_t loop_end{};
        Ramp gain{};
        bool stop_when_silent{};
    };
    struct Pending {
        const Song* song{};
        MusicTransition transition{};
        double bar_tick{};
    };
    struct Bus {
        float volume{1.0F};
        float pan{};
        bool muted{};
    };
    struct Stored {
        std::uint64_t id{};
        std::unique_ptr<const AudioSample> sample;
        std::uint64_t free_after{}; // Zero while loaded.
    };

    [[nodiscard]] core::Result<void> push(const Message& message);
    [[nodiscard]] core::Result<void> push_voice(Op op, VoiceId voice, VoiceParams params = {});
    void collect() noexcept;
    void apply(const Message& message) noexcept;
    [[nodiscard]] Voice* claim_voice(int priority) noexcept;
    void start_voice(const Message& message) noexcept;
    void apply_music(const Message& message) noexcept;
    void clear_deck(std::size_t deck) noexcept;
    void start_song(const Song* song, const MusicTransition& transition) noexcept;
    void set_loop(std::uint32_t start, std::uint32_t end) noexcept;
    void start_note(std::size_t deck, const SongNote& note) noexcept;
    void set_tempo(Transport& transport) noexcept;
    void advance(std::size_t frames) noexcept;
    // Acts on everything due now; returns the frames until the next event.
    [[nodiscard]] std::size_t sequence(std::size_t frames) noexcept;
    [[nodiscard]] std::size_t sequence_deck(std::size_t deck, std::size_t frames) noexcept;
    void mix(Voice& voice, std::span<float> samples) noexcept;
    void mix_note(Voice& voice, std::span<float> samples) noexcept;
    struct Gains {
        float mono{};
        float left{};
        float right{};
    };
    [[nodiscard]] Gains gains(const Voice& voice, std::size_t offset) const noexcept;

    AudioFormat format_;
    std::vector<Message> queue_;
    std::atomic<std::uint64_t> read_{};    // Messages applied; written by render().
    std::atomic<std::uint64_t> written_{}; // Messages queued; written by control.
    std::atomic<std::uint64_t> frames_{};

    // Control thread only.
    std::vector<Stored> samples_;
    std::vector<StoredSong> songs_;
    std::uint64_t last_id_{};

    // Render thread only.
    std::array<Transport, 2> decks_{}; // The second holds the outgoing song.
    std::size_t current_{};
    Pending pending_{};
    std::vector<BusProcessor> processors_; // One per bus.
    std::vector<float> scratch_;
    std::uint64_t started_{}; // Voices started.
    std::vector<Voice> voices_;
    std::array<Bus, audio_bus_count> buses_{};
    float master_{1.0F};
    double phase_{}; // In cycles.
    double step_{};
    float amplitude_{};

    // Published by render().
    std::vector<std::atomic<std::uint64_t>> playing_;
    std::atomic<std::uint64_t> rejected_{};
    std::atomic<MusicState> music_state_{MusicState::stopped};
    std::atomic<std::uint32_t> music_position_{};
    std::atomic<bool> transition_pending_{};
};

// Owns the device and the real-time state. Call it from one thread only.
class AudioSystem {
public:
    // A null backend selects SDL.
    explicit AudioSystem(std::unique_ptr<AudioBackend> backend = nullptr);
    ~AudioSystem();

    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;

    [[nodiscard]] core::Result<void> initialize(const AudioConfig& config = {});
    void shutdown() noexcept;
    [[nodiscard]] bool is_initialized() const noexcept;

    // Never waits. Fails when the queue is full or the command is invalid.
    [[nodiscard]] core::Result<void> submit(const AudioCommand& command);

    // The mixer, for samples, voices and buses. Null while not initialized;
    // shutdown() destroys it and frees every sample.
    [[nodiscard]] AudioProcessor* mixer() noexcept;

    // Zero values while not initialized.
    [[nodiscard]] AudioFormat format() const noexcept;
    [[nodiscard]] std::uint64_t frames_rendered() const noexcept;

private:
    std::unique_ptr<AudioBackend> backend_;
    std::unique_ptr<AudioProcessor> processor_;
    AudioFormat format_{0, 0};
    std::uint64_t last_id_{};
};

} // namespace retroforge::engine
