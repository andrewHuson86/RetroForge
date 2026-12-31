#include <retroforge/engine/audio.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

namespace core = retroforge::core;
namespace engine = retroforge::engine;

namespace {

// At 8000 frames a second and 125 beats a minute, a tick is 40 frames.
constexpr float tempo = 125.0F;
constexpr std::size_t tick = 40;

core::InstrumentData flat()
{
    return {.attack_ms = 0, .decay_ms = 0, .sustain = 1.0F, .release_ms = 0, .volume = 0.25F};
}

core::AssetId new_id() { return core::AssetId::generate().value(); }

// One track, one pattern of the given length, placed at the start.
core::MusicData song(std::uint32_t length, std::vector<core::MusicNote> notes)
{
    core::MusicData data;
    data.tempo_bpm = tempo;
    data.patterns = {{length, std::move(notes)}};
    data.tracks = {{"lead", new_id(), 1.0F, 0.0F, {{0, 0}}}};
    return data;
}

engine::SongId load(engine::AudioProcessor& mixer, const core::MusicData& data)
{
    const std::vector<core::InstrumentData> instruments(data.tracks.size(), flat());
    const auto loaded = mixer.load_song(data, instruments);
    REQUIRE(loaded);
    return loaded.value();
}

std::vector<float> render(engine::AudioProcessor& mixer, std::size_t frames,
                          std::size_t block = 64)
{
    std::vector<float> out(frames);
    for (std::size_t at = 0; at < frames; at += block) {
        mixer.render(std::span<float>(out).subspan(at, std::min(block, frames - at)));
    }
    return out;
}

// Whether exactly the frames [from, to) of each listed range make sound.
bool sounds_only(const std::vector<float>& out,
                 const std::vector<std::pair<std::size_t, std::size_t>>& ranges)
{
    for (std::size_t i = 0; i < out.size(); ++i) {
        const bool expected = std::any_of(ranges.begin(), ranges.end(),
            [i](const auto& range) { return i >= range.first && i < range.second; });
        if ((out[i] != 0.0F) != expected) return false;
    }
    return true;
}

} // namespace

TEST_CASE("Sequencer places notes and rests on exact frames", "[sequencer]")
{
    const auto data = song(20, {{2, 3, 69, 127}, {10, 5, 69, 127}});
    for (const std::size_t block : {1U, 7U, 64U, 4096U}) {
        engine::AudioProcessor mixer{{8000, 1}, 8};
        REQUIRE(mixer.play_music(load(mixer, data)));
        const auto out = render(mixer, 1000, block);
        REQUIRE(sounds_only(out, {{2 * tick, 5 * tick}, {10 * tick, 15 * tick}}));
        REQUIRE(out[2 * tick] == 0.25F);
        REQUIRE(mixer.music_state() == engine::MusicState::stopped);
        REQUIRE(mixer.music_position() == 20);
        REQUIRE(mixer.active_voices() == 0);
    }
}

TEST_CASE("Sequencer plays tracks together with velocity and pan", "[sequencer]")
{
    auto data = song(4, {{0, 4, 69, 127}});
    data.patterns.push_back({4, {{0, 4, 69, 127}}});
    data.tracks[0].pan = -1.0F;
    data.tracks.push_back({"bass", new_id(), 0.5F, 1.0F, {{1, 0}}});

    engine::AudioProcessor mixer{{8000, 2}, 8};
    REQUIRE(mixer.play_music(load(mixer, data)));
    const auto out = render(mixer, 2 * tick, 2 * tick);
    REQUIRE(out[0] == 0.25F);  // Left: the first track.
    REQUIRE(out[1] == 0.125F); // Right: the second, at half volume.
    REQUIRE(mixer.active_voices() == 2);

    REQUIRE(mixer.set_bus_muted(engine::AudioBus::music, true));
    for (const float value : render(mixer, 2 * tick)) REQUIRE(value == 0.0F);
}

TEST_CASE("Sequencer loops a region without gaps or drift", "[sequencer]")
{
    // An intro of 4 ticks, then a loop of 8 that is filled by two notes.
    auto data = song(12, {{0, 2, 69, 127}, {4, 4, 69, 127}, {8, 4, 69, 127}});
    data.loop_start = 4;
    data.loop_end = 12;

    engine::AudioProcessor mixer{{8000, 1}, 8};
    REQUIRE(mixer.play_music(load(mixer, data)));
    const auto out = render(mixer, 100 * 8 * tick, 333);
    // The intro plays once; after it there is never a silent frame.
    REQUIRE(sounds_only(out, {{0, 2 * tick}, {4 * tick, out.size()}}));
    REQUIRE(mixer.music_state() == engine::MusicState::playing);
    REQUIRE(mixer.music_position() >= 4);
    REQUIRE(mixer.music_position() < 12);
    REQUIRE(mixer.active_voices() == 1);

    // Frame 0 of every pass is the first frame of a new square wave.
    for (std::size_t pass = 1; pass < 99; ++pass) {
        REQUIRE(out[4 * tick + pass * 8 * tick] == 0.25F);
    }

    // A tick that is not a whole number of frames keeps its average length.
    REQUIRE(mixer.play_music(load(mixer, data)));
    REQUIRE(mixer.set_music_tempo(120.0F)); // 41.67 frames a tick.
    static_cast<void>(render(mixer, 8000 * 60, 500)); // 60 s is 11520 ticks.
    REQUIRE(mixer.music_position() == 4 + (11520 - 4) % 8);
}

TEST_CASE("Sequencer changes tempo without changing pitch", "[sequencer]")
{
    const auto data = song(96, {{0, 40, 69, 127}});
    engine::AudioProcessor slow{{8000, 1}, 8};
    engine::AudioProcessor changed{{8000, 1}, 8};
    REQUIRE(slow.play_music(load(slow, data)));
    REQUIRE(changed.play_music(load(changed, data)));

    const auto before = render(slow, 10 * tick);
    REQUIRE(render(changed, 10 * tick) == before);
    REQUIRE(changed.set_music_tempo(tempo * 2));

    // The same samples, so the same pitch, but the note ends 30 ticks of 20
    // frames later instead of 30 ticks of 40.
    const auto slow_out = render(slow, 40 * tick);
    const auto fast_out = render(changed, 40 * tick);
    REQUIRE(std::equal(fast_out.begin(), fast_out.begin() + 30 * tick / 2, slow_out.begin()));
    REQUIRE(sounds_only(slow_out, {{0, 30 * tick}}));
    REQUIRE(sounds_only(fast_out, {{0, 30 * tick / 2}}));

    // Playing again returns to the song's tempo.
    REQUIRE(changed.play_music(load(changed, data)));
    REQUIRE(sounds_only(render(changed, 50 * tick), {{0, 40 * tick}}));

    REQUIRE_FALSE(changed.set_music_tempo(19.0F));
    REQUIRE_FALSE(changed.set_music_tempo(401.0F));
    REQUIRE_FALSE(changed.set_music_tempo(std::numeric_limits<float>::quiet_NaN()));
}

TEST_CASE("Sequencer pauses, resumes and stops", "[sequencer]")
{
    const auto data = song(20, {{0, 6, 69, 127}, {8, 4, 69, 127}});
    engine::AudioProcessor whole{{8000, 1}, 8};
    REQUIRE(whole.play_music(load(whole, data)));
    const auto expected = render(whole, 20 * tick);

    engine::AudioProcessor mixer{{8000, 1}, 8};
    const auto id = load(mixer, data);
    REQUIRE(mixer.play_music(id));
    auto out = render(mixer, 3 * tick);
    REQUIRE(mixer.pause_music());
    for (const float value : render(mixer, 500)) REQUIRE(value == 0.0F);
    REQUIRE(mixer.music_state() == engine::MusicState::paused);
    REQUIRE(mixer.music_position() == 3);
    REQUIRE(mixer.resume_music());
    const auto rest = render(mixer, 17 * tick);
    out.insert(out.end(), rest.begin(), rest.end());
    REQUIRE(out == expected);

    REQUIRE(mixer.play_music(id));
    static_cast<void>(render(mixer, tick));
    REQUIRE(mixer.stop_music());
    for (const float value : render(mixer, 500)) REQUIRE(value == 0.0F);
    REQUIRE(mixer.music_state() == engine::MusicState::stopped);
    REQUIRE(mixer.music_position() == 0);
    REQUIRE(mixer.active_voices() == 0);
    REQUIRE(mixer.resume_music()); // Nothing to resume.
    for (const float value : render(mixer, 500)) REQUIRE(value == 0.0F);

    REQUIRE(mixer.play_music(id));
    REQUIRE(mixer.stop_all());
    for (const float value : render(mixer, 500)) REQUIRE(value == 0.0F);
    REQUIRE(mixer.music_state() == engine::MusicState::stopped);
}

TEST_CASE("Sequencer releases notes and shares voices by priority", "[sequencer]")
{
    const auto data = song(20, {{0, 2, 69, 127}});
    auto ringing = flat();
    ringing.release_ms = 10; // 80 frames.
    engine::AudioProcessor mixer{{8000, 1}, 8, 1};
    const std::vector instruments{ringing};
    const auto id = mixer.load_song(data, instruments).value();
    REQUIRE(mixer.play_music(id));
    // The first release frame is still at full level; the level is zero after 80.
    REQUIRE(sounds_only(render(mixer, 300), {{0, 2 * tick + 80}}));

    REQUIRE(mixer.play_music(id));
    static_cast<void>(render(mixer, 1));
    // An effect of default priority cannot take the only voice from the music.
    REQUIRE(mixer.play_note(flat(), {440.0F, 100}));
    static_cast<void>(render(mixer, 1));
    REQUIRE(mixer.rejected_voices() == 1);
}

TEST_CASE("Sequencer songs are checked and safely unloaded", "[sequencer]")
{
    const auto data = song(20, {{0, 20, 69, 127}});
    engine::AudioProcessor mixer{{8000, 1}, 8};
    REQUIRE_FALSE(mixer.load_song(data, {}));
    auto bad = flat();
    bad.volume = 2.0F;
    REQUIRE_FALSE(mixer.load_song(data, std::vector{bad}));
    REQUIRE_FALSE(mixer.play_music({99}));

    const auto id = load(mixer, data);
    REQUIRE(mixer.play_music(id));
    static_cast<void>(render(mixer, tick));
    REQUIRE(mixer.unload_song(id));
    REQUIRE_FALSE(mixer.play_music(id));
    REQUIRE(mixer.resident_songs() == 1); // Until render() lets go.
    for (const float value : render(mixer, tick)) REQUIRE(value == 0.0F);
    REQUIRE(mixer.resident_songs() == 0);
    REQUIRE(mixer.music_state() == engine::MusicState::stopped);
}

TEST_CASE("Music definitions save, reload and validate", "[sequencer]")
{
    auto data = song(384, {{0, 96, 60, 90}});
    data.beats_per_bar = 3;
    data.beat_unit = 8;
    data.loop_start = 96;
    data.loop_end = 384;
    core::AssetMetadata metadata;
    metadata.id = new_id();
    metadata.kind = core::AssetKind::music_definition;
    metadata.display_name = "Theme";
    metadata.description = "A test song.";
    metadata.dependencies = {{data.tracks[0].instrument, "instrument"}};

    const core::MusicDefinition music{metadata, data};
    const core::JsonMusicDefinitionCodec codec;
    const auto saved = codec.serialize(music);
    REQUIRE(saved);
    const auto loaded = codec.deserialize(saved.value());
    REQUIRE(loaded);
    const auto* reloaded = dynamic_cast<const core::MusicDefinition*>(loaded.value().get());
    REQUIRE(reloaded != nullptr);
    REQUIRE(reloaded->data() == data);
    REQUIRE(reloaded->metadata() == metadata);

    core::AssetRegistry registry;
    REQUIRE_FALSE(engine::music_instruments(music, registry)); // Missing.
    auto instrument = metadata;
    instrument.id = data.tracks[0].instrument;
    instrument.kind = core::AssetKind::instrument_definition;
    instrument.dependencies.clear();
    REQUIRE(registry.register_asset(
        std::make_shared<core::InstrumentDefinition>(instrument, flat())));
    const auto found = engine::music_instruments(music, registry);
    REQUIRE(found);
    REQUIRE(found.value() == std::vector{flat()});

    auto unlisted = metadata;
    unlisted.dependencies.clear();
    REQUIRE_FALSE(core::MusicDefinition{unlisted, data}.validate());
    REQUIRE_FALSE(codec.deserialize("{}"));

    const auto rejects = [&data](auto&& change) {
        auto copy = data;
        change(copy);
        return !core::validate_music(copy);
    };
    REQUIRE(rejects([](auto& d) { d.tempo_bpm = 10.0F; }));
    REQUIRE(rejects([](auto& d) { d.beat_unit = 3; }));
    REQUIRE(rejects([](auto& d) { d.patterns[0].notes[0].length = 385; }));
    REQUIRE(rejects([](auto& d) { d.patterns[0].notes[0].velocity = 0; }));
    REQUIRE(rejects([](auto& d) { d.tracks[0].arrangement[0].pattern = 1; }));
    REQUIRE(rejects([](auto& d) { d.tracks[0].arrangement.clear(); }));
    REQUIRE(rejects([](auto& d) { d.loop_end = 385; }));
    REQUIRE(rejects([](auto& d) { d.loop_start = 384; }));
}
