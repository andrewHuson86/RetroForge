#pragma once

#include <retroforge/core/result.hpp>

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

// Real-time state: a bounded single-producer, single-consumer command queue and
// the test tone. One thread may call submit() while one other calls render().
class AudioProcessor final : public AudioSource {
public:
    // The format and capacity must already be valid; AudioSystem checks them.
    AudioProcessor(AudioFormat format, std::size_t command_capacity);

    [[nodiscard]] core::Result<void> submit(const AudioCommand& command);
    void render(std::span<float> samples) noexcept override;
    [[nodiscard]] std::uint64_t frames_rendered() const noexcept;

private:
    AudioFormat format_;
    std::vector<AudioCommand> queue_; // One slot stays empty.
    std::atomic<std::size_t> head_{}; // Next to read; written by render().
    std::atomic<std::size_t> tail_{}; // Next to write; written by submit().
    std::atomic<std::uint64_t> frames_{};
    double phase_{}; // In cycles.
    double step_{};
    float amplitude_{};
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

    // Zero values while not initialized.
    [[nodiscard]] AudioFormat format() const noexcept;
    [[nodiscard]] std::uint64_t frames_rendered() const noexcept;

private:
    std::unique_ptr<AudioBackend> backend_;
    std::unique_ptr<AudioProcessor> processor_;
    AudioFormat format_{0, 0};
};

} // namespace retroforge::engine
