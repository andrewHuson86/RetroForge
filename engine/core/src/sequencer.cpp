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
constexpr std::uint32_t maximum_fade_ms = 60000;

core::Result<void> rejected(const char* code, const char* message)
{
    return core::Result<void>::failure({core::ErrorCategory::invalid_argument, code, message});
}

std::uint32_t end_of(std::uint32_t loop_end, const Song& song)
{
    return loop_end != 0 ? loop_end : song.length;
}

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
              {instruments.begin(), instruments.end()}, {}, {},
              music.beats_per_bar * core::music_ticks_per_quarter * 4 / music.beat_unit};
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
    return switch_music(id, {.priority = priority});
}

core::Result<void> AudioProcessor::switch_music(SongId id, const MusicTransition& transition)
{
    if (transition.sync > MusicSync::loop_end) {
        return rejected("audio.music.sync", "Unknown music sync.");
    }
    if (transition.fade_ms > maximum_fade_ms) {
        return rejected("audio.music.fade", "A fade lasts at most 60000 ms.");
    }
    collect();
    for (const auto& stored : songs_) {
        if (stored.id == id.value && stored.free_after == 0) {
            return push({.op = Op::play_music, .song = stored.song.get(),
                         .transition = transition});
        }
    }
    return core::Result<void>::failure(missing_song());
}

core::Result<void> AudioProcessor::cancel_music_transition()
{
    collect();
    return push({.op = Op::cancel_transition});
}

core::Result<void> AudioProcessor::fade_music(float volume, std::uint32_t ms)
{
    // Written so that NaN fails.
    if (!(volume >= 0.0F && volume <= 1.0F)) {
        return rejected("audio.volume", "Volume must be between 0 and 1.");
    }
    if (ms > maximum_fade_ms) {
        return rejected("audio.music.fade", "A fade lasts at most 60000 ms.");
    }
    collect();
    return push({.op = Op::music_fade, .amount = volume, .start = ms});
}

core::Result<void> AudioProcessor::fade_out_music(std::uint32_t ms)
{
    if (ms > maximum_fade_ms) {
        return rejected("audio.music.fade", "A fade lasts at most 60000 ms.");
    }
    collect();
    return push({.op = Op::music_fade_out, .start = ms});
}

core::Result<void> AudioProcessor::set_music_rate(float rate)
{
    if (!(rate >= 0.25F && rate <= 4.0F)) {
        return rejected("audio.rate", "Rate must be from 0.25 to 4.");
    }
    collect();
    return push({.op = Op::music_rate, .amount = rate});
}

core::Result<void> AudioProcessor::set_music_pitch(float semitones)
{
    if (!(semitones >= -24.0F && semitones <= 24.0F)) {
        return rejected("audio.music.pitch", "Pitch must be from -24 to 24 semitones.");
    }
    collect();
    return push({.op = Op::music_pitch, .amount = semitones});
}

core::Result<void> AudioProcessor::set_music_loop(std::uint32_t start, std::uint32_t end)
{
    if ((start != 0 || end != 0) && (start >= end || end > core::max_music_ticks)) {
        return rejected("audio.music.loop", "A loop must start before it ends.");
    }
    collect();
    return push({.op = Op::music_loop, .start = start, .end = end});
}

bool AudioProcessor::music_transition_pending() const noexcept
{
    return transition_pending_.load(std::memory_order_relaxed);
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

// deck is an index into decks_.
void AudioProcessor::clear_deck(std::size_t deck) noexcept
{
    for (auto& voice : voices_) {
        if (voice.deck == deck + 1) voice = {};
    }
    decks_[deck] = {};
}

void AudioProcessor::set_tempo(Transport& transport) noexcept
{
    if (transport.frames_per_tick > 0.0) {
        transport.anchor +=
            static_cast<double>(transport.elapsed) / transport.frames_per_tick;
    }
    transport.elapsed = 0;
    transport.frames_per_tick = format_.sample_rate * 60.0 /
        (static_cast<double>(transport.tempo) * transport.rate *
         core::music_ticks_per_quarter);
}

void AudioProcessor::start_song(const Song* song, const MusicTransition& transition) noexcept
{
    pending_ = {};
    std::uint64_t fade = std::uint64_t{transition.fade_ms} *
        static_cast<std::uint64_t>(format_.sample_rate) / 1000;
    Transport& old = decks_[current_];
    if (fade != 0 && old.state == MusicState::playing) {
        old.gain = {old.gain.at(0), 0.0F, 0, fade};
        old.stop_when_silent = true;
        current_ = 1 - current_;
        clear_deck(current_);
    } else {
        // Paused music is cut. With nothing playing, the new song fades in.
        if (old.state == MusicState::paused) fade = 0;
        clear_deck(0);
        clear_deck(1);
    }
    Transport& deck = decks_[current_];
    deck.song = song;
    deck.state = MusicState::playing;
    deck.priority = transition.priority;
    deck.tempo = song->tempo_bpm;
    deck.loop_start = song->loop_start;
    deck.loop_end = song->loop_end;
    deck.gain = {0.0F, 1.0F, 0, fade};
    set_tempo(deck);
}

void AudioProcessor::set_loop(std::uint32_t start, std::uint32_t end) noexcept
{
    Transport& deck = decks_[current_];
    if (deck.state == MusicState::stopped || end > deck.song->length) return;
    deck.loop_start = start;
    deck.loop_end = end;
    const double now = deck.anchor + static_cast<double>(deck.elapsed) / deck.frames_per_tick;
    double position = now;
    if (end != 0 && now >= end) {
        for (auto& voice : voices_) {
            if (voice.deck == current_ + 1 && !voice.released) {
                voice.released = true;
                voice.synth.release();
            }
        }
        position = start;
        deck.anchor = position;
        deck.elapsed = 0;
        deck.next = static_cast<std::size_t>(std::lower_bound(
            deck.song->notes.begin(), deck.song->notes.end(), start,
            [](const SongNote& note, std::uint32_t tick) { return note.start < tick; }) -
            deck.song->notes.begin());
    }
    if (pending_.song != nullptr) {
        pending_.bar_tick = std::ceil(position / deck.song->bar - 1.0e-9) * deck.song->bar;
    }
}

void AudioProcessor::apply_music(const Message& message) noexcept
{
    Transport& deck = decks_[current_];
    const auto frames = [this](std::uint32_t ms) {
        return std::uint64_t{ms} * static_cast<std::uint64_t>(format_.sample_rate) / 1000;
    };
    switch (message.op) {
    case Op::play_music:
        // Decided here, where the state is never a block out of date.
        if (message.transition.keep_current && deck.song == message.song &&
            deck.state != MusicState::stopped && !deck.stop_when_silent) {
            pending_ = {};
            for (auto& each : decks_) {
                if (each.state == MusicState::paused) each.state = MusicState::playing;
            }
            return;
        }
        if (message.transition.sync == MusicSync::immediate ||
            deck.state == MusicState::stopped) {
            start_song(message.song, message.transition);
        } else {
            const double now =
                deck.anchor + static_cast<double>(deck.elapsed) / deck.frames_per_tick;
            pending_ = {message.song, message.transition,
                        std::ceil(now / deck.song->bar - 1.0e-9) * deck.song->bar};
        }
        return;
    case Op::cancel_transition: pending_ = {}; return;
    case Op::pause_music:
        for (auto& each : decks_) {
            if (each.state == MusicState::playing) each.state = MusicState::paused;
        }
        return;
    case Op::resume_music:
        for (auto& each : decks_) {
            if (each.state == MusicState::paused) each.state = MusicState::playing;
        }
        return;
    case Op::music_tempo:
    case Op::music_rate:
        if (deck.state == MusicState::stopped) return;
        // Fold the time so far into the anchor before the speed changes.
        deck.anchor += static_cast<double>(deck.elapsed) / deck.frames_per_tick;
        deck.elapsed = 0;
        deck.frames_per_tick = 0.0;
        if (message.op == Op::music_tempo) deck.tempo = message.frequency;
        else deck.rate = message.amount;
        set_tempo(deck);
        return;
    case Op::music_pitch:
        if (deck.state != MusicState::stopped) deck.semitones = message.amount;
        return;
    case Op::music_loop: set_loop(message.start, message.end); return;
    case Op::music_fade:
        if (deck.state == MusicState::stopped) return;
        deck.gain = {deck.gain.at(0), message.amount, 0, frames(message.start)};
        deck.stop_when_silent = false;
        return;
    case Op::music_fade_out:
        pending_ = {};
        if (deck.state == MusicState::stopped) return;
        deck.gain = {deck.gain.at(0), 0.0F, 0, frames(message.start)};
        deck.stop_when_silent = true;
        if (message.start == 0 || deck.state == MusicState::paused) clear_deck(current_);
        return;
    case Op::unload_song:
        if (pending_.song == message.song) pending_ = {};
        for (std::size_t i = 0; i < decks_.size(); ++i) {
            if (decks_[i].song == message.song) clear_deck(i);
        }
        return;
    case Op::stop_music: // Also the tails of a song that has ended.
        pending_ = {};
        clear_deck(0);
        clear_deck(1);
        return;
    default: return;
    }
}

void AudioProcessor::start_note(std::size_t deck, const SongNote& note) noexcept
{
    const Transport& transport = decks_[deck];
    Voice* target = claim_voice(transport.priority);
    if (target == nullptr) return;
    const Song& song = *transport.song;
    *target = {++started_ | music_voice_bit, nullptr,
               {.bus = AudioBus::music, .volume = note.volume, .pan = song.pans[note.track],
                .priority = transport.priority}};
    target->order = started_;
    target->deck = deck + 1;
    target->off_tick = note.end;
    target->synth.hold(song.instruments[note.track], note.frequency, format_.sample_rate);
}

namespace {

// The first frame at or after a tick, counted from the anchor.
template <typename Transport>
std::int64_t frame_of(const Transport& transport, double tick) noexcept
{
    return static_cast<std::int64_t>(
        std::ceil((tick - transport.anchor) * transport.frames_per_tick - 1.0e-6));
}

} // namespace

std::size_t AudioProcessor::sequence(std::size_t frames) noexcept
{
    // A due switch happens first, so it wins over a loop or the song's end.
    if (pending_.song != nullptr && decks_[current_].state == MusicState::playing) {
        const Transport& deck = decks_[current_];
        double tick = end_of(deck.loop_end, *deck.song);
        if (pending_.transition.sync == MusicSync::bar) tick = std::min(tick, pending_.bar_tick);
        const auto wait = frame_of(deck, tick) - static_cast<std::int64_t>(deck.elapsed);
        if (wait <= 0) start_song(pending_.song, pending_.transition);
        else frames = std::min(frames, static_cast<std::size_t>(wait));
    }
    for (std::size_t i = 0; i < decks_.size(); ++i) {
        frames = sequence_deck(i, frames);
        const Transport& deck = decks_[i];
        // A fade-out ends on its exact frame.
        if (deck.stop_when_silent && deck.gain.done < deck.gain.length) {
            frames = static_cast<std::size_t>(std::min<std::uint64_t>(
                frames, deck.gain.length - deck.gain.done));
        }
    }
    return frames;
}

std::size_t AudioProcessor::sequence_deck(std::size_t deck, std::size_t frames) noexcept
{
    Transport& transport = decks_[deck];
    if (transport.state != MusicState::playing) return frames;
    const Song& song = *transport.song;
    const bool looping = transport.loop_end != 0;
    const std::uint32_t end = end_of(transport.loop_end, song);
    const auto release = [](Voice& voice) {
        voice.released = true;
        voice.synth.release();
    };
    const auto first_from = [&song](std::uint32_t tick) {
        return static_cast<std::size_t>(std::lower_bound(
            song.notes.begin(), song.notes.end(), tick,
            [](const SongNote& note, std::uint32_t at) { return note.start < at; }) -
            song.notes.begin());
    };

    auto now = static_cast<std::int64_t>(transport.elapsed);
    if (now >= frame_of(transport, end)) {
        // Notes still sounding fade with their release, over the loop.
        for (auto& voice : voices_) {
            if (voice.deck == deck + 1 && !voice.released) release(voice);
        }
        if (!looping) {
            transport.state = MusicState::stopped;
            transport.position = end;
            return frames;
        }
        const double past = transport.anchor +
            static_cast<double>(transport.elapsed) / transport.frames_per_tick - end;
        transport.anchor = transport.loop_start + std::max(0.0, past);
        transport.elapsed = 0;
        now = 0;
        transport.next = first_from(transport.loop_start);
    }

    std::int64_t boundary = frame_of(transport, end);
    for (auto& voice : voices_) {
        if (voice.deck != deck + 1 || voice.released) continue;
        const auto off = frame_of(transport, voice.off_tick);
        if (off <= now) release(voice);
        else boundary = std::min(boundary, off);
    }
    while (transport.next < song.notes.size()) {
        const SongNote& note = song.notes[transport.next];
        if (note.start >= end) break;
        const auto on = frame_of(transport, note.start);
        if (on > now) {
            boundary = std::min(boundary, on);
            break;
        }
        start_note(deck, note);
        ++transport.next;
        boundary = std::min(boundary, frame_of(transport, note.end));
    }
    return std::min(frames, static_cast<std::size_t>(boundary - now));
}

// Moves time and fades past the frames just mixed.
void AudioProcessor::advance(std::size_t frames) noexcept
{
    for (std::size_t i = 0; i < decks_.size(); ++i) {
        Transport& deck = decks_[i];
        if (deck.state == MusicState::paused) continue;
        if (deck.state == MusicState::playing) deck.elapsed += frames;
        deck.gain.done = std::min(deck.gain.length, deck.gain.done + frames);
        if (deck.stop_when_silent && deck.gain.done == deck.gain.length) clear_deck(i);
    }
}

} // namespace retroforge::engine
