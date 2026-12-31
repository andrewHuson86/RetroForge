#include <retroforge/engine/audio.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <thread>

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
