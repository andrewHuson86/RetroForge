#include <retroforge/engine/audio.hpp>

#include <algorithm>
#include <cmath>

namespace retroforge::engine {
namespace {

// Music voice ids are made on the audio thread. This bit keeps them apart from
// the ids the control thread hands out.
constexpr std::uint64_t music_voice_bit = std::uint64_t{1} << 63;

// Notes that may start on the same tick: the largest voice limit.
constexpr std::size_t maximum_chord = 256;

core::Error missing_song()
{
    return {core::ErrorCategory::not_found, "audio.song_not_loaded",
            "The song id does not name a loaded song."};
}

} // namespace

core::Result<std::vector<core::InstrumentData>> music_instruments(
    const core::MusicDefinition& music, const core::AssetRegistry& registry)
{
    using Instruments = std::vector<core::InstrumentData>;
    if (const auto valid = music.validate(); !valid) {
        return core::Result<Instruments>::failure(valid.error());
    }
    Instruments instruments;
    for (const auto& track : music.data().tracks) {
        const auto found = registry.find(track.instrument);
        if (!found) return core::Result<Instruments>::failure(found.error());
        const auto* instrument =
            dynamic_cast<const core::InstrumentDefinition*>(found.value().get());
        if (instrument == nullptr) {
            return core::Result<Instruments>::failure({core::ErrorCategory::invalid_argument,
                "audio.song.instrument_kind", "A track's instrument is not an instrument."});
        }
        instruments.push_back(instrument->data());
    }
    return core::Result<Instruments>::success(std::move(instruments));
}

core::Result<SongId> AudioProcessor::load_song(
    const core::MusicData& music, std::span<const core::InstrumentData> instruments)
{
    collect();
    const auto fail = [](core::Error error) {
        return core::Result<SongId>::failure(std::move(error));
    };
    if (const auto valid = core::validate_music(music); !valid) return fail(valid.error());
    if (instruments.size() != music.tracks.size()) {
        return fail({core::ErrorCategory::invalid_argument, "audio.song.instrument_count",
                     "A song needs one instrument for each track."});
    }
    for (const auto& instrument : instruments) {
        if (const auto valid = core::validate_instrument(instrument); !valid) {
            return fail(valid.error());
        }
    }

    Song song{music.tempo_bpm, core::music_length(music), music.loop_start, music.loop_end,
              {instruments.begin(), instruments.end()}, {}, {}};
    for (std::uint32_t index = 0; index < music.tracks.size(); ++index) {
        const auto& track = music.tracks[index];
        song.pans.push_back(track.pan);
        for (const auto& placement : track.arrangement) {
            for (const auto& note : music.patterns[placement.pattern].notes) {
                const auto start = placement.start + note.start;
                song.notes.push_back({start, start + note.length, index,
                    note_frequency(note.note),
                    track.volume * static_cast<float>(note.velocity) / 127.0F});
            }
        }
    }
    std::stable_sort(song.notes.begin(), song.notes.end(),
        [](const SongNote& lhs, const SongNote& rhs) { return lhs.start < rhs.start; });
    for (std::size_t i = maximum_chord; i < song.notes.size(); ++i) {
        if (song.notes[i].start == song.notes[i - maximum_chord].start) {
            return fail({core::ErrorCategory::invalid_argument, "audio.song.chord",
                         "At most 256 notes can start together."});
        }
    }

    const auto id = ++last_id_;
    songs_.push_back({id, std::make_unique<const Song>(std::move(song)), 0});
    return core::Result<SongId>::success({id});
}

core::Result<void> AudioProcessor::unload_song(SongId id)
{
    collect();
    for (auto& stored : songs_) {
        if (stored.id == id.value && stored.free_after == 0) {
            const auto sent = push({.op = Op::unload_song, .song = stored.song.get()});
            if (sent) stored.free_after = written_.load(std::memory_order_relaxed);
            return sent;
        }
    }
    return core::Result<void>::failure(missing_song());
}

std::size_t AudioProcessor::resident_songs() noexcept
{
    collect();
    return songs_.size();
}

core::Result<void> AudioProcessor::play_music(SongId id, int priority)
{
    collect();
    for (const auto& stored : songs_) {
        if (stored.id == id.value && stored.free_after == 0) {
            return push({.op = Op::play_music, .params = {.priority = priority},
                         .song = stored.song.get()});
        }
    }
    return core::Result<void>::failure(missing_song());
}

core::Result<void> AudioProcessor::pause_music()
{
    collect();
    return push({.op = Op::pause_music});
}

core::Result<void> AudioProcessor::resume_music()
{
    collect();
    return push({.op = Op::resume_music});
}

core::Result<void> AudioProcessor::stop_music()
{
    collect();
    return push({.op = Op::stop_music});
}

core::Result<void> AudioProcessor::set_music_tempo(float bpm)
{
    // Written so that NaN fails.
    if (!(bpm >= core::min_music_tempo && bpm <= core::max_music_tempo)) {
        return core::Result<void>::failure({core::ErrorCategory::invalid_argument,
            "audio.music.tempo", "Tempo must be from 20 to 400 beats a minute."});
    }
    collect();
    return push({.op = Op::music_tempo, .frequency = bpm});
}

MusicState AudioProcessor::music_state() const noexcept
{
    return music_state_.load(std::memory_order_relaxed);
}

std::uint32_t AudioProcessor::music_position() const noexcept
{
    return music_position_.load(std::memory_order_relaxed);
}

// Everything below runs on the audio thread.

void AudioProcessor::clear_music_voices() noexcept
{
    for (auto& voice : voices_) {
        if (voice.music) voice = {};
    }
}

void AudioProcessor::set_tempo(float bpm) noexcept
{
    if (transport_.frames_per_tick > 0.0) {
        transport_.anchor +=
            static_cast<double>(transport_.elapsed) / transport_.frames_per_tick;
    }
    transport_.elapsed = 0;
    transport_.frames_per_tick = format_.sample_rate * 60.0 /
        (static_cast<double>(bpm) * core::music_ticks_per_quarter);
}

void AudioProcessor::apply_music(const Message& message) noexcept
{
    switch (message.op) {
    case Op::play_music:
        clear_music_voices();
        transport_ = {.song = message.song, .state = MusicState::playing,
                      .priority = message.params.priority};
        set_tempo(message.song->tempo_bpm);
        return;
    case Op::pause_music:
        if (transport_.state == MusicState::playing) transport_.state = MusicState::paused;
        return;
    case Op::resume_music:
        if (transport_.state == MusicState::paused) transport_.state = MusicState::playing;
        return;
    case Op::music_tempo:
        if (transport_.state != MusicState::stopped) set_tempo(message.frequency);
        return;
    case Op::unload_song:
        if (transport_.song != message.song) return;
        [[fallthrough]];
    case Op::stop_music:
        clear_music_voices(); // Also the tails of a song that has ended.
        transport_ = {};
        return;
    default: return;
    }
}

void AudioProcessor::start_note(const SongNote& note) noexcept
{
    Voice* target = claim_voice(transport_.priority);
    if (target == nullptr) return;
    const Song& song = *transport_.song;
    *target = {++started_ | music_voice_bit, nullptr,
               {.bus = AudioBus::music, .volume = note.volume, .pan = song.pans[note.track],
                .priority = transport_.priority}};
    target->order = started_;
    target->music = true;
    target->off_tick = note.end;
    target->synth.hold(song.instruments[note.track], note.frequency, format_.sample_rate);
}

// The first frame at or after a tick, counted from the anchor.
std::int64_t AudioProcessor::frame_of(double tick) const noexcept
{
    return static_cast<std::int64_t>(
        std::ceil((tick - transport_.anchor) * transport_.frames_per_tick - 1.0e-6));
}

std::size_t AudioProcessor::sequence(std::size_t frames) noexcept
{
    Transport& transport = transport_;
    if (transport.state != MusicState::playing) return frames;
    const Song& song = *transport.song;
    const bool looping = song.loop_end != 0;
    const std::uint32_t end = looping ? song.loop_end : song.length;
    const auto release = [](Voice& voice) {
        voice.released = true;
        voice.synth.release();
    };

    auto now = static_cast<std::int64_t>(transport.elapsed);
    if (now >= frame_of(end)) {
        // Notes still sounding fade with their release, over the loop.
        for (auto& voice : voices_) {
            if (voice.music && !voice.released) release(voice);
        }
        if (!looping) {
            transport.state = MusicState::stopped;
            transport.position = end;
            return frames;
        }
        const double past = transport.anchor +
            static_cast<double>(transport.elapsed) / transport.frames_per_tick - end;
        transport.anchor = song.loop_start + std::max(0.0, past);
        transport.elapsed = 0;
        now = 0;
        transport.next = static_cast<std::size_t>(std::lower_bound(
            song.notes.begin(), song.notes.end(), song.loop_start,
            [](const SongNote& note, std::uint32_t tick) { return note.start < tick; }) -
            song.notes.begin());
    }

    std::int64_t boundary = frame_of(end);
    for (auto& voice : voices_) {
        if (!voice.music || voice.released) continue;
        const auto off = frame_of(voice.off_tick);
        if (off <= now) release(voice);
        else boundary = std::min(boundary, off);
    }
    while (transport.next < song.notes.size()) {
        const SongNote& note = song.notes[transport.next];
        if (note.start >= end) break;
        const auto on = frame_of(note.start);
        if (on > now) {
            boundary = std::min(boundary, on);
            break;
        }
        start_note(note);
        ++transport.next;
        boundary = std::min(boundary, frame_of(note.end));
    }
    return std::min(frames, static_cast<std::size_t>(boundary - now));
}

} // namespace retroforge::engine
