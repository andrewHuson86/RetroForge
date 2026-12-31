#include <retroforge/engine/audio.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <thread>
#include <vector>

namespace engine = retroforge::engine;
namespace core = retroforge::core;

namespace {

struct FakeState {
    engine::AudioSource* source{};
    engine::AudioFormat chosen{8000, 2};
    bool fail_open{};
    bool fail_start{};
    int closes{};
};

class FakeBackend final : public engine::AudioBackend {
public:
    explicit FakeBackend(FakeState& state) : state_(state) {}

    core::Result<engine::AudioFormat> open(engine::AudioFormat) override
    {
        if (state_.fail_open) {
            return core::Result<engine::AudioFormat>::failure(
                {core::ErrorCategory::internal, "fake.open", "No device."});
        }
        return core::Result<engine::AudioFormat>::success(state_.chosen);
    }
    core::Result<void> start(engine::AudioSource& source) override
    {
        if (state_.fail_start) {
            return core::Result<void>::failure(
                {core::ErrorCategory::internal, "fake.start", "Cannot start."});
        }
        state_.source = &source;
        return core::Result<void>::success();
    }
    void close() noexcept override
    {
        state_.source = nullptr;
        ++state_.closes;
    }

private:
    FakeState& state_;
};

// Selects an SDL audio driver for one test and restores the default.
struct DriverHint {
    explicit DriverHint(const char* name)
    {
        set = SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, name, SDL_HINT_OVERRIDE);
    }
    ~DriverHint() { SDL_ResetHint(SDL_HINT_AUDIO_DRIVER); }
    bool set{};
};

constexpr engine::AudioCommand tone{engine::AudioCommandType::start_test_tone, 1000.0F, 0.5F};
constexpr engine::AudioCommand stop{engine::AudioCommandType::stop_test_tone};

} // namespace

TEST_CASE("Audio test tone follows commands at block boundaries", "[audio]")
{
    engine::AudioProcessor processor{{8000, 2}, 4};
    std::array<float, 32> block{};
    block.fill(1.0F);
    processor.render(block);
    for (const float sample : block) REQUIRE(sample == 0.0F);

    REQUIRE(processor.submit(tone));
    processor.render(block);
    // 1000 Hz at 8000 Hz: a peak on the third frame, the same in both channels.
    REQUIRE(block[0] == 0.0F);
    REQUIRE(std::abs(block[4] - 0.5F) < 0.0001F);
    REQUIRE(block[4] == block[5]);
    REQUIRE(std::abs(block[12] + 0.5F) < 0.0001F);

    REQUIRE(processor.submit(stop));
    processor.render(block);
    for (const float sample : block) REQUIRE(sample == 0.0F);
    REQUIRE(processor.frames_rendered() == 48);
}

TEST_CASE("Audio command queue is bounded and recovers", "[audio]")
{
    engine::AudioProcessor processor{{8000, 1}, 2};
    std::array<float, 8> block{};
    for (int round = 0; round < 5; ++round) {
        REQUIRE(processor.submit(tone));
        REQUIRE(processor.submit(stop));
        const auto full = processor.submit(tone);
        REQUIRE_FALSE(full);
        REQUIRE(full.error().code == "audio.queue_full");
        processor.render(block);
        for (const float sample : block) REQUIRE(sample == 0.0F); // Stop came last.
    }
}

TEST_CASE("Audio commands reach a concurrent consumer", "[audio]")
{
    engine::AudioProcessor processor{{8000, 1}, 4};
    std::atomic<bool> done{};
    std::thread consumer([&] {
        std::array<float, 16> block{};
        while (!done) processor.render(block);
        processor.render(block);
    });
    int sent = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (sent < 1000 && std::chrono::steady_clock::now() < deadline) {
        if (processor.submit(sent % 2 == 0 ? tone : stop)) ++sent;
        else std::this_thread::yield();
    }
    done = true;
    consumer.join();
    REQUIRE(sent == 1000);
}

TEST_CASE("Audio rejects invalid commands and configuration", "[audio]")
{
    FakeState state;
    engine::AudioSystem audio{std::make_unique<FakeBackend>(state)};
    REQUIRE(audio.submit(stop).error().code == "audio.not_initialized");

    REQUIRE(audio.initialize({7999, 0, 4}).error().code == "audio.config.sample_rate");
    REQUIRE(audio.initialize({0, 3, 4}).error().code == "audio.config.channels");
    REQUIRE(audio.initialize({0, 0, 0}).error().code == "audio.config.command_capacity");
    REQUIRE(audio.initialize({0, 0, 4097}).error().code == "audio.config.command_capacity");
    REQUIRE_FALSE(audio.is_initialized());

    REQUIRE(audio.initialize());
    auto bad = tone;
    bad.frequency = 4000.0F;
    REQUIRE(audio.submit(bad).error().code == "audio.command.frequency");
    bad.frequency = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(audio.submit(bad).error().code == "audio.command.frequency");
    bad = tone;
    bad.amplitude = 1.5F;
    REQUIRE(audio.submit(bad).error().code == "audio.command.amplitude");
    bad.type = static_cast<engine::AudioCommandType>(99);
    REQUIRE(audio.submit(bad).error().code == "audio.command.type");
}

namespace {

engine::AudioSample constant(float value, std::size_t frames = 64)
{
    return {8000, 1, std::vector<float>(frames, value)};
}

bool close_to(float a, float b) { return std::abs(a - b) < 0.0001F; }

} // namespace

TEST_CASE("Mixer adds voices with voice, bus and master controls", "[audio][mixer]")
{
    engine::AudioProcessor mixer{{8000, 2}, 16};
    const auto quarter = mixer.load_sample(constant(0.25F)).value();
    const auto half = mixer.load_sample(constant(0.5F)).value();
    std::array<float, 4> block{};

    const auto a = mixer.play(quarter).value();
    REQUIRE(mixer.play(half, {.bus = engine::AudioBus::music}));
    mixer.render(block);
    REQUIRE(close_to(block[0], 0.75F));
    REQUIRE(close_to(block[1], 0.75F));

    REQUIRE(mixer.set_voice_volume(a, 0.0F));
    REQUIRE(mixer.set_bus_volume(engine::AudioBus::music, 0.5F));
    REQUIRE(mixer.set_bus_pan(engine::AudioBus::music, 1.0F));
    mixer.render(block);
    REQUIRE(block[0] == 0.0F);
    REQUIRE(close_to(block[1], 0.25F));

    REQUIRE(mixer.set_voice_volume(a, 1.0F));
    REQUIRE(mixer.set_voice_pan(a, -1.0F));
    REQUIRE(mixer.set_bus_muted(engine::AudioBus::music, true));
    REQUIRE(mixer.set_master_volume(0.5F));
    mixer.render(block);
    REQUIRE(close_to(block[0], 0.125F));
    REQUIRE(block[1] == 0.0F);

    REQUIRE(mixer.set_bus_muted(engine::AudioBus::music, false));
    REQUIRE(mixer.set_master_volume(1.0F));
    mixer.render(block);
    REQUIRE(close_to(block[1], 0.25F)); // The bus volume and pan were kept.

    REQUIRE(mixer.stop_all());
    mixer.render(block);
    for (const float value : block) REQUIRE(value == 0.0F);
    REQUIRE(mixer.active_voices() == 0);

    const auto loud = mixer.load_sample(constant(0.8F)).value();
    REQUIRE(mixer.play(loud));
    REQUIRE(mixer.play(loud));
    mixer.render(block);
    REQUIRE(block[0] == 1.0F); // The mix is clamped.
}

TEST_CASE("Mixer voices pause, restart, loop and end", "[audio][mixer]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16};
    const auto ramp = mixer.load_sample({8000, 1, {0.1F, 0.2F, 0.3F}}).value();
    std::array<float, 2> block{};

    const auto once = mixer.play(ramp).value();
    mixer.render(block);
    REQUIRE(close_to(block[1], 0.2F));
    REQUIRE(mixer.voice_active(once));
    REQUIRE(mixer.pause(once));
    mixer.render(block);
    REQUIRE(block[0] == 0.0F);
    REQUIRE(mixer.voice_active(once));
    REQUIRE(mixer.resume(once));
    mixer.render(block);
    REQUIRE(close_to(block[0], 0.3F));
    REQUIRE(block[1] == 0.0F);
    REQUIRE_FALSE(mixer.voice_active(once));
    REQUIRE(mixer.restart(once)); // Ended: ignored.

    const auto looped = mixer.play(ramp, {.loop = true}).value();
    std::array<float, 7> longer{};
    mixer.render(longer);
    for (std::size_t i = 0; i < longer.size(); ++i) {
        REQUIRE(close_to(longer[i], 0.1F * static_cast<float>(i % 3 + 1)));
    }
    REQUIRE(mixer.restart(looped));
    mixer.render(block);
    REQUIRE(close_to(block[0], 0.1F));
    REQUIRE(mixer.stop(looped));
    mixer.render(block);
    REQUIRE(block[0] == 0.0F);
    REQUIRE_FALSE(mixer.voice_active(looped));
}

TEST_CASE("Mixer resamples and maps channels", "[audio][mixer]")
{
    engine::AudioProcessor slow{{16000, 1}, 4};
    const auto id = slow.load_sample({8000, 2, {0.0F, 0.2F, 0.4F, 0.6F}}).value();
    REQUIRE(slow.play(id));
    std::array<float, 5> block{};
    slow.render(block);
    REQUIRE(close_to(block[0], 0.1F));
    REQUIRE(close_to(block[1], 0.3F)); // Halfway between the two frames.
    REQUIRE(close_to(block[2], 0.5F));
    REQUIRE(close_to(block[3], 0.5F)); // The last frame holds.
    REQUIRE(block[4] == 0.0F);
}

TEST_CASE("Mixer voice limit follows priority then age", "[audio][mixer]")
{
    engine::AudioProcessor mixer{{8000, 1}, 16, 2};
    const auto id = mixer.load_sample(constant(0.1F)).value();
    std::array<float, 1> block{};
    const auto important = mixer.play(id, {.priority = 5}).value();
    const auto older = mixer.play(id).value();
    mixer.render(block);

    const auto newer = mixer.play(id).value();
    mixer.render(block);
    REQUIRE(mixer.voice_active(important));
    REQUIRE_FALSE(mixer.voice_active(older));
    REQUIRE(mixer.voice_active(newer));

    const auto weak = mixer.play(id, {.priority = -1}).value();
    mixer.render(block);
    REQUIRE_FALSE(mixer.voice_active(weak));
    REQUIRE(mixer.rejected_voices() == 1);
    REQUIRE(mixer.active_voices() == 2);
}

TEST_CASE("Mixer frees a sample only after render stops using it", "[audio][mixer]")
{
    engine::AudioProcessor mixer{{8000, 1}, 2};
    const auto id = mixer.load_sample(constant(0.5F)).value();
    std::array<float, 4> block{};
    const auto voice = mixer.play(id, {.loop = true}).value();
    mixer.render(block);

    REQUIRE(mixer.stop_all());
    REQUIRE(mixer.stop_all());
    REQUIRE(mixer.unload_sample(id).error().code == "audio.queue_full");
    mixer.render(block);
    const auto again = mixer.play(id, {.loop = true}).value(); // Still loaded.
    REQUIRE(mixer.unload_sample(id));
    REQUIRE(mixer.resident_samples() == 1); // Not yet seen by render().
    REQUIRE(mixer.play(id).error().code == "audio.sample_not_loaded");
    REQUIRE(mixer.unload_sample(id).error().code == "audio.sample_not_loaded");
    mixer.render(block);
    REQUIRE(block[0] == 0.0F);
    REQUIRE_FALSE(mixer.voice_active(voice));
    REQUIRE_FALSE(mixer.voice_active(again));
    REQUIRE(mixer.resident_samples() == 0);
}

TEST_CASE("Mixer works while another thread renders", "[audio][mixer]")
{
    engine::AudioProcessor mixer{{8000, 2}, 8, 4};
    std::atomic<bool> done{};
    std::thread consumer([&] {
        std::array<float, 64> block{};
        while (!done) mixer.render(block);
        mixer.render(block);
    });
    int finished = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (finished < 500 && std::chrono::steady_clock::now() < deadline) {
        const auto id = mixer.load_sample(constant(0.5F, 256)).value();
        static_cast<void>(mixer.play(id, {.loop = true}));
        while (!mixer.unload_sample(id)) std::this_thread::yield();
        ++finished;
    }
    done = true;
    consumer.join();
    REQUIRE(finished == 500);
    REQUIRE(mixer.resident_samples() == 0);
    REQUIRE(mixer.active_voices() == 0);
}

TEST_CASE("Mixer rejects bad input and keeps ids across restarts", "[audio][mixer]")
{
    FakeState state;
    engine::AudioSystem audio{std::make_unique<FakeBackend>(state)};
    REQUIRE(audio.mixer() == nullptr);
    REQUIRE(audio.initialize({0, 0, 4, 0}).error().code == "audio.config.max_voices");
    REQUIRE(audio.initialize({0, 0, 4, 257}).error().code == "audio.config.max_voices");
    REQUIRE(audio.initialize());
    auto* mixer = audio.mixer();

    for (const auto& bad : std::vector<engine::AudioSample>{{7999, 1, {0.0F}}, {8000, 3, {0.0F, 0.0F, 0.0F}},
             {8000, 1, {}}, {8000, 2, {0.0F}}, {8000, 1, {1.5F}},
             {8000, 1, {std::numeric_limits<float>::quiet_NaN()}}}) {
        REQUIRE(mixer->load_sample(bad).error().code == "audio.sample_invalid");
    }
    const auto first = mixer->load_sample(constant(0.1F)).value();
    REQUIRE(mixer->play(first, {.volume = 2.0F}).error().code == "audio.volume");
    REQUIRE(mixer->play(first, {.pan = -2.0F}).error().code == "audio.pan");
    REQUIRE(mixer->play(first, {.bus = static_cast<engine::AudioBus>(9)}).error().code ==
            "audio.bus");
    REQUIRE(mixer->set_bus_volume(static_cast<engine::AudioBus>(-1), 1.0F).error().code ==
            "audio.bus");
    REQUIRE(mixer->stop({}).error().code == "audio.voice");

    audio.shutdown();
    REQUIRE(audio.initialize());
    const auto second = audio.mixer()->load_sample(constant(0.1F)).value();
    REQUIRE(second.value > first.value);
    REQUIRE(audio.mixer()->play(first).error().code == "audio.sample_not_loaded");
}

TEST_CASE("Audio system negotiates, fails and shuts down safely", "[audio]")
{
    FakeState state;
    {
        engine::AudioSystem audio{std::make_unique<FakeBackend>(state)};
        audio.shutdown(); // Before initialize.

        state.fail_open = true;
        REQUIRE(audio.initialize().error().code == "fake.open");
        state.fail_open = false;
        state.chosen = {8000, 6};
        REQUIRE(audio.initialize().error().code == "audio.format_unsupported");
        state.chosen = {8000, 2};
        state.fail_start = true;
        REQUIRE(audio.initialize().error().code == "fake.start");
        REQUIRE_FALSE(audio.is_initialized());
        REQUIRE(audio.format() == engine::AudioFormat{0, 0});
        state.fail_start = false;

        REQUIRE(audio.initialize());
        REQUIRE(audio.format() == engine::AudioFormat{8000, 2});
        REQUIRE(audio.initialize().error().code == "audio.already_initialized");
        const int before = state.closes;
        audio.shutdown();
        audio.shutdown();
        REQUIRE(state.closes == before + 1);
        REQUIRE(state.source == nullptr);
        REQUIRE(audio.initialize()); // Left open for the destructor.
    }
    REQUIRE(state.source == nullptr);
}

TEST_CASE("SDL audio backend runs without the game loop", "[audio][sdl]")
{
    const DriverHint hint{"dummy"};
    REQUIRE(hint.set);
    engine::AudioSystem audio;
    for (int round = 0; round < 2; ++round) {
        REQUIRE(audio.initialize({22050, 1, 8}));
        REQUIRE(audio.format() == engine::AudioFormat{22050, 1});
        REQUIRE(audio.submit(tone));
        // Nothing here drives the audio; only SDL's thread can advance it.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (audio.frames_rendered() < 2000 && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        REQUIRE(audio.frames_rendered() >= 2000);
        audio.shutdown();
        REQUIRE(audio.frames_rendered() == 0);
    }
    REQUIRE(audio.initialize()); // The device chooses the format.
    REQUIRE(audio.format().sample_rate >= 8000);
}

TEST_CASE("SDL audio backend reports an unavailable driver", "[audio][sdl]")
{
    const DriverHint hint{"retroforge_no_such_driver"};
    REQUIRE(hint.set);
    engine::AudioSystem audio;
    const auto result = audio.initialize();
    REQUIRE_FALSE(result);
    REQUIRE(result.error().code == "audio.sdl_init_failed");
    REQUIRE_FALSE(audio.is_initialized());
}
