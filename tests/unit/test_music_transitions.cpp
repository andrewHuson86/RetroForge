#include <retroforge/engine/audio.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace core = retroforge::core;
namespace engine = retroforge::engine;
using Catch::Approx;

namespace {

// At 8000 frames a second and 125 beats a minute, a tick is 40 frames.
constexpr std::size_t tick = 40;
constexpr std::size_t bar = 384 * tick;

// A pulse instrument: the size of its output is always its level.
core::InstrumentData flat(float volume)
{
    return {.pulse_duty = 0.95F, .attack_ms = 0, .decay_ms = 0, .sustain = 1.0F,
            .release_ms = 0, .volume = volume};
}

// One note that lasts the whole song.
engine::SongId load(engine::AudioProcessor& mixer, float level, std::uint32_t length = 768,
                    std::uint32_t loop_end = 0)
{
    core::MusicData data;
    data.tempo_bpm = 125.0F;
    data.patterns = {{length, {{0, length, 0, 127}}}};
    data.tracks = {{"lead", core::AssetId::generate().value(), 1.0F, 0.0F, {{0, 0}}}};
    data.loop_end = loop_end;
    const std::vector instruments{flat(level)};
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

// The size of the output; the sign of the slow pulse does not matter.
float level(const std::vector<float>& out, std::size_t at) { return std::abs(out.at(at)); }

} // namespace

TEST_CASE("Music crossfades linearly between two songs", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto first = load(mixer, 0.5F);
    const auto second = load(mixer, 0.25F);
    REQUIRE(mixer.play_music(first));
    REQUIRE(level(render(mixer, 100), 99) == Approx(0.5F));
    REQUIRE(mixer.switch_music(second, {.fade_ms = 100})); // 800 frames.
    const auto out = render(mixer, 1000);
    REQUIRE(level(out, 0) == Approx(0.5F));
    REQUIRE(level(out, 400) == Approx(0.25F + 0.125F));
    REQUIRE(level(out, 800) == Approx(0.25F));
    REQUIRE(mixer.active_voices() == 1);
}

TEST_CASE("Music switches on the next bar and at the loop end", "[transition]")
{
    for (const auto sync : {engine::MusicSync::bar, engine::MusicSync::loop_end}) {
        engine::AudioProcessor mixer{{8000, 1}, 16};
        const auto first = load(mixer, 0.5F, 768, 768);
        const auto second = load(mixer, 0.25F);
        const std::size_t due = sync == engine::MusicSync::bar ? bar : 2 * bar;
        REQUIRE(mixer.play_music(first));
        render(mixer, 1000);
        REQUIRE(mixer.switch_music(second, {.sync = sync}));
        const auto out = render(mixer, due);
        REQUIRE(level(out, due - 1001) == Approx(0.5F));
        REQUIRE(level(out, due - 1000) == Approx(0.25F));
        REQUIRE_FALSE(mixer.music_transition_pending());
    }
}

TEST_CASE("A waiting switch can be cancelled or replaced", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto first = load(mixer, 0.5F);
    const auto second = load(mixer, 0.25F);
    const auto third = load(mixer, 0.125F);
    const engine::MusicTransition next_bar{.sync = engine::MusicSync::bar};

    REQUIRE(mixer.play_music(first));
    render(mixer, 100);
    REQUIRE(mixer.switch_music(second, next_bar));
    render(mixer, 100);
    REQUIRE(mixer.music_transition_pending());
    REQUIRE(mixer.cancel_music_transition());
    REQUIRE(level(render(mixer, bar), bar - 1) == Approx(0.5F));

    REQUIRE(mixer.switch_music(second, next_bar));
    REQUIRE(mixer.switch_music(third, next_bar));
    REQUIRE(level(render(mixer, bar), bar - 1) == Approx(0.125F));

    // Unloading the waiting song drops the request.
    REQUIRE(mixer.switch_music(second, next_bar));
    REQUIRE(mixer.unload_song(second));
    REQUIRE(level(render(mixer, 64), 63) == Approx(0.125F));
    REQUIRE_FALSE(mixer.music_transition_pending());
}

TEST_CASE("A switch during a crossfade cuts the oldest song", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto first = load(mixer, 0.5F);
    const auto second = load(mixer, 0.25F);
    const auto third = load(mixer, 0.125F);
    REQUIRE(mixer.play_music(first));
    render(mixer, 64);
    REQUIRE(mixer.switch_music(second, {.fade_ms = 100}));
    render(mixer, 400);
    REQUIRE(mixer.switch_music(third, {.fade_ms = 100}));
    const auto out = render(mixer, 1000);
    REQUIRE(level(out, 0) == Approx(0.125F)); // The second song, from half gain.
    REQUIRE(level(out, 999) == Approx(0.125F));
    REQUIRE(mixer.active_voices() == 1);
}

TEST_CASE("Music fades to a volume and out, and pause holds a fade", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto song = load(mixer, 0.5F);
    REQUIRE(mixer.switch_music(song, {.fade_ms = 100}));
    auto out = render(mixer, 900);
    REQUIRE(level(out, 400) == Approx(0.25F));
    REQUIRE(level(out, 899) == Approx(0.5F));
    REQUIRE(mixer.fade_music(0.5F, 100));
    REQUIRE(level(render(mixer, 900), 899) == Approx(0.25F));
    REQUIRE(mixer.fade_out_music(100));
    REQUIRE(level(render(mixer, 400), 0) == Approx(0.25F));
    REQUIRE(mixer.pause_music());
    REQUIRE(level(render(mixer, 1000), 999) == 0.0F);
    REQUIRE(mixer.resume_music());
    out = render(mixer, 500);
    REQUIRE(level(out, 0) == Approx(0.125F));
    REQUIRE(level(out, 499) == 0.0F);
    REQUIRE(mixer.music_state() == engine::MusicState::stopped);
    REQUIRE(mixer.active_voices() == 0);
}

TEST_CASE("Music rate, tempo and loop region change while playing", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto song = load(mixer, 0.5F);
    REQUIRE(mixer.play_music(song));
    REQUIRE(mixer.set_music_rate(2.0F));
    render(mixer, 100 * tick);
    REQUIRE(mixer.music_position() == 200);
    REQUIRE(mixer.set_music_pitch(12.0F)); // Speed is unchanged.
    render(mixer, 10 * tick);
    REQUIRE(mixer.music_position() == 220);
    REQUIRE(mixer.set_music_loop(10, 100)); // Behind the position: jump.
    render(mixer, 10 * tick);
    REQUIRE(mixer.music_position() == 30);
    render(mixer, 45 * tick);
    REQUIRE(mixer.music_position() == 30); // One lap of 90 ticks.
    REQUIRE(mixer.set_music_loop(0, 0));
    render(mixer, 500 * tick);
    REQUIRE(mixer.music_state() == engine::MusicState::stopped);
    REQUIRE(mixer.music_position() == 768);
}

TEST_CASE("Voice rate changes how fast a sample plays", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto sample = mixer.load_sample({8000, 1, std::vector<float>(800, 0.5F)});
    REQUIRE(sample);
    const auto voice = mixer.play(sample.value());
    REQUIRE(voice);
    REQUIRE(mixer.set_voice_rate(voice.value(), 2.0F));
    const auto out = render(mixer, 800);
    REQUIRE(out[399] == 0.5F);
    REQUIRE(out[400] == 0.0F);
}

TEST_CASE("Bus effects process playing sound and keep tails", "[effects]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto sample = mixer.load_sample({8000, 1, {0.3F}});
    REQUIRE(sample);
    const auto play = [&](const engine::BusEffects& effects, std::size_t frames) {
        REQUIRE(mixer.set_bus_effects(engine::AudioBus::effects, effects));
        REQUIRE(mixer.play(sample.value()));
        return render(mixer, frames);
    };
    REQUIRE(play({.drive = 1.0F}, 8)[0] > 0.9F);
    REQUIRE(play({.bits = 2}, 8)[0] == 0.5F);
    auto out = play({.downsample = 4}, 8);
    REQUIRE(out[3] == 0.3F);
    REQUIRE(out[4] == 0.0F);
    out = play({.lowpass_hz = 100.0F}, 8);
    REQUIRE((out[0] > 0.0F && out[0] < 0.05F && out[1] > 0.0F));
    REQUIRE(play({.highpass_hz = 1000.0F}, 8)[1] < 0.0F);
    out = play({.delay_ms = 10.0F, .delay_feedback = 0.5F, .delay_mix = 1.0F}, 200);
    REQUIRE(out[80] == Approx(0.3F));
    REQUIRE(out[160] == Approx(0.15F));

    out = play({.reverb_mix = 1.0F}, 2000);
    REQUIRE(std::any_of(out.begin() + 100, out.end(), [](float v) { return v != 0.0F; }));
    REQUIRE(mixer.set_bus_muted(engine::AudioBus::effects, true));
    for (const float value : render(mixer, 500)) REQUIRE(value == 0.0F);
    REQUIRE(mixer.set_bus_muted(engine::AudioBus::effects, false));
    REQUIRE(play({}, 8)[0] == 0.3F); // Off again: the signal is untouched.
}

TEST_CASE("Transition and effect requests are validated", "[transition]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto song = load(mixer, 0.5F);
    REQUIRE_FALSE(mixer.switch_music({}, {}));
    REQUIRE_FALSE(mixer.switch_music(song, {.fade_ms = 60001}));
    REQUIRE_FALSE(mixer.fade_music(2.0F, 0));
    REQUIRE_FALSE(mixer.fade_out_music(60001));
    REQUIRE_FALSE(mixer.set_music_rate(0.0F));
    REQUIRE_FALSE(mixer.set_music_pitch(25.0F));
    REQUIRE_FALSE(mixer.set_music_loop(5, 5));
    REQUIRE_FALSE(mixer.set_voice_rate({}, 1.0F));
    REQUIRE_FALSE(mixer.set_bus_effects(engine::AudioBus::music, {.bits = 17}));
    REQUIRE_FALSE(mixer.set_bus_effects(engine::AudioBus::music, {.delay_feedback = 1.0F}));
}
