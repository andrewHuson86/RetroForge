#include <retroforge/engine/audio.hpp>

#include <retroforge/core/asset_registry.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace core = retroforge::core;
namespace engine = retroforge::engine;

namespace {

// Full level at once and no release, so samples show the bare waveform.
core::InstrumentData flat(core::Waveform waveform)
{
    return {.waveform = waveform, .attack_ms = 0, .decay_ms = 0, .sustain = 1.0F,
            .release_ms = 0, .volume = 1.0F};
}

std::vector<float> render(const core::InstrumentData& instrument, const engine::SynthNote& note)
{
    engine::SynthVoice voice;
    voice.start(instrument, note, 8000);
    std::vector<float> samples;
    while (!voice.finished()) samples.push_back(voice.next());
    return samples;
}

int rising_edges(const std::vector<float>& samples)
{
    int count = 0;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        if (samples[i - 1] < 0.0F && samples[i] >= 0.0F) ++count;
    }
    return count;
}

core::AssetMetadata metadata(core::AssetKind kind)
{
    core::AssetMetadata data;
    data.id = core::AssetId::generate().value();
    data.kind = kind;
    data.display_name = "Synth";
    data.description = "A test asset.";
    return data;
}

} // namespace

TEST_CASE("Synth produces each waveform", "[synth]")
{
    // 1000 Hz at 8000 frames a second is 8 frames a cycle.
    const engine::SynthNote note{1000.0F, 2};
    const auto pulse = render(flat(core::Waveform::pulse), note);
    REQUIRE(pulse.size() == 16);
    for (std::size_t i = 0; i < 8; ++i) REQUIRE(pulse[i] == (i < 4 ? 1.0F : -1.0F));

    auto narrow = flat(core::Waveform::pulse);
    narrow.pulse_duty = 0.25F;
    const auto thin = render(narrow, note);
    REQUIRE(std::count(thin.begin(), thin.begin() + 8, 1.0F) == 2);

    const auto saw = render(flat(core::Waveform::sawtooth), note);
    REQUIRE(saw[0] == -1.0F);
    REQUIRE(saw[2] == -0.5F);
    const auto triangle = render(flat(core::Waveform::triangle), note);
    REQUIRE(triangle[0] == -1.0F);
    REQUIRE(triangle[2] == 0.0F);
    REQUIRE(triangle[4] == 1.0F);
    const auto sine = render(flat(core::Waveform::sine), note);
    REQUIRE(std::abs(sine[2] - 1.0F) < 0.0001F);
    REQUIRE(std::abs(sine[6] + 1.0F) < 0.0001F);
}

TEST_CASE("Synth noise repeats with its seed", "[synth]")
{
    auto noise = flat(core::Waveform::noise);
    const engine::SynthNote note{500.0F, 50};
    const auto first = render(noise, note);
    REQUIRE(render(noise, note) == first);
    REQUIRE(std::all_of(first.begin(), first.end(),
                        [](float v) { return v >= -1.0F && v <= 1.0F; }));
    noise.noise_seed = 2;
    REQUIRE(render(noise, note) != first);
    noise.noise_seed = 0;
    const auto zero = render(noise, note);
    REQUIRE(std::any_of(zero.begin(), zero.end(), [&](float v) { return v != zero[0]; }));
}

TEST_CASE("Synth envelope, tuning, slide and vibrato shape a note", "[synth]")
{
    auto instrument = flat(core::Waveform::pulse);
    instrument.attack_ms = 10;
    instrument.decay_ms = 10;
    instrument.sustain = 0.5F;
    instrument.release_ms = 10;
    const auto samples = render(instrument, {1000.0F, 30});
    REQUIRE(samples.size() == 320); // 30 ms held and 10 ms released.
    const auto level = [&samples](std::size_t frame) { return std::abs(samples[frame]); };
    REQUIRE(level(0) == 0.0F);
    REQUIRE(std::abs(level(40) - 0.5F) < 0.001F);   // Half way up.
    REQUIRE(std::abs(level(80) - 1.0F) < 0.001F);
    REQUIRE(std::abs(level(200) - 0.5F) < 0.001F);  // Sustain.
    REQUIRE(std::abs(level(280) - 0.25F) < 0.001F); // Half released.

    const engine::SynthNote second{200.0F, 1000};
    auto tuned = flat(core::Waveform::sine);
    const int base = rising_edges(render(tuned, second));
    REQUIRE(std::abs(base - 200) <= 1);
    tuned.tune_cents = 1200.0F;
    REQUIRE(std::abs(rising_edges(render(tuned, second)) - 400) <= 1);
    tuned.tune_cents = 0.0F;
    REQUIRE(rising_edges(render(tuned, {200.0F, 1000, 12.0F})) > base + 50);
    auto vibrato = flat(core::Waveform::sine);
    vibrato.vibrato_hz = 6.0F;
    vibrato.vibrato_cents = 100.0F;
    REQUIRE(render(vibrato, second) != render(flat(core::Waveform::sine), second));
    REQUIRE(engine::note_frequency(69) == 440.0F);
    REQUIRE(engine::note_frequency(81) == 880.0F);
}

TEST_CASE("Mixer plays notes on voices", "[synth][audio]")
{
    engine::AudioProcessor processor{{8000, 2}, 8, 1};
    const auto square = flat(core::Waveform::pulse);
    const auto played = processor.play_note(square, {1000.0F, 4}, {.pan = 1.0F});
    REQUIRE(played);
    std::array<float, 32> block{}; // 16 of the note's 32 frames.
    processor.render(block);
    REQUIRE(block[0] == 0.0F);
    REQUIRE(block[1] == 1.0F);
    REQUIRE(processor.voice_active(played.value()));
    const auto start = block;

    REQUIRE(processor.restart(played.value()));
    processor.render(block);
    REQUIRE(block == start);
    REQUIRE(processor.pause(played.value()));
    processor.render(block);
    REQUIRE(block[1] == 0.0F);
    REQUIRE(processor.resume(played.value()));
    processor.render(block);
    REQUIRE_FALSE(processor.voice_active(played.value()));

    // A higher priority keeps the only voice.
    REQUIRE(processor.play_note(square, {1000.0F, 100}, {.priority = 1}));
    REQUIRE(processor.play_note(square, {1000.0F, 100}));
    processor.render(block);
    REQUIRE(processor.rejected_voices() == 1);
}

TEST_CASE("Mixer output does not depend on block size", "[synth][audio]")
{
    const core::InstrumentData instrument{.waveform = core::Waveform::noise};
    const auto run = [&instrument](std::size_t block) {
        engine::AudioProcessor processor{{8000, 1}, 4};
        REQUIRE(processor.play_note(instrument, {440.0F, 20, -5.0F}));
        std::vector<float> out(1200);
        for (std::size_t at = 0; at < out.size(); at += block) {
            processor.render(std::span{out}.subspan(at, std::min(block, out.size() - at)));
        }
        return out;
    };
    REQUIRE(run(1200) == run(7));
}

TEST_CASE("Mixer rejects invalid notes", "[synth][audio]")
{
    engine::AudioProcessor processor{{8000, 2}, 1};
    const core::InstrumentData good;
    auto bad = good;
    bad.pulse_duty = 1.0F;
    REQUIRE_FALSE(processor.play_note(bad, {}));
    bad = good;
    bad.sustain = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_FALSE(processor.play_note(bad, {}));
    REQUIRE_FALSE(processor.play_note(good, {4000.0F, 10}));
    REQUIRE_FALSE(processor.play_note(good, {440.0F, 0}));
    REQUIRE_FALSE(processor.play_note(good, {440.0F, 10, 49.0F}));
    REQUIRE_FALSE(processor.play_note(good, {}, {.loop = true}));
    REQUIRE(processor.play_note(good, {}));
    const auto full = processor.play_note(good, {});
    REQUIRE_FALSE(full);
    REQUIRE(full.error().code == "audio.queue_full");
}

TEST_CASE("Instruments and sound effects save and reload", "[synth]")
{
    const core::InstrumentData data{core::Waveform::noise, 0.25F, 1, 2, 0.3F, 4, 0.6F,
                                    -50.0F, 5.5F, 20.0F, 99};
    const core::InstrumentDefinition instrument{
        metadata(core::AssetKind::instrument_definition), data};
    const core::JsonInstrumentDefinitionCodec instruments;
    const auto text = instruments.serialize(instrument);
    REQUIRE(text);
    const auto loaded = instruments.deserialize(text.value());
    REQUIRE(loaded);
    REQUIRE(dynamic_cast<const core::InstrumentDefinition&>(*loaded.value()).data() == data);

    auto meta = metadata(core::AssetKind::sound_effect_definition);
    meta.dependencies.push_back({instrument.id(), std::string{core::sound_instrument_role}});
    const core::SoundEffectData effect{72, 250, -12.0F};
    const core::JsonSoundEffectDefinitionCodec effects;
    const auto saved = effects.serialize(core::SoundEffectDefinition{meta, effect});
    REQUIRE(saved);
    const auto reloaded = effects.deserialize(saved.value());
    REQUIRE(reloaded);
    const auto& result = dynamic_cast<const core::SoundEffectDefinition&>(*reloaded.value());
    REQUIRE(result.data() == effect);
    REQUIRE(result.instrument_id() == instrument.id());

    REQUIRE_FALSE(instruments.deserialize(saved.value())); // Wrong kind.
    auto broken = text.value();
    broken.replace(broken.find("\"noise\""), 7, "\"organ\"");
    REQUIRE_FALSE(instruments.deserialize(broken));
    core::AssetRegistry registry;
    REQUIRE(registry.register_asset(reloaded.value()));
    const core::SoundEffectReferenceValidator references;
    REQUIRE(references.validate(registry).messages().empty());
    auto other = metadata(core::AssetKind::sound_effect_definition);
    other.dependencies.push_back({meta.id, std::string{core::sound_instrument_role}});
    REQUIRE(registry.register_asset(
        std::make_shared<core::SoundEffectDefinition>(other, effect)));
    REQUIRE(references.validate(registry).messages().size() == 1);
    meta.dependencies.clear();
    REQUIRE_FALSE(effects.serialize(core::SoundEffectDefinition{meta, effect}));
}
