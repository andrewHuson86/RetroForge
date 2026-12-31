#include <retroforge/engine/audio.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace retroforge::engine {
namespace {

constexpr int minimum_rate = 8000;
constexpr int maximum_rate = 192000;
constexpr int maximum_channels = 2;
constexpr std::size_t maximum_capacity = 4096;

core::Error invalid(std::string code, std::string message)
{
    return {core::ErrorCategory::invalid_argument, std::move(code), std::move(message)};
}

bool valid_rate(int rate) { return rate >= minimum_rate && rate <= maximum_rate; }
bool valid_channels(int channels) { return channels >= 1 && channels <= maximum_channels; }

} // namespace

AudioProcessor::AudioProcessor(AudioFormat format, std::size_t command_capacity)
    : format_(format), queue_(command_capacity + 1)
{
    static_assert(std::atomic<std::size_t>::is_always_lock_free);
}

core::Result<void> AudioProcessor::submit(const AudioCommand& command)
{
    if (command.type == AudioCommandType::start_test_tone) {
        // Written so that NaN fails.
        const float limit = static_cast<float>(format_.sample_rate) / 2.0F;
        if (!(command.frequency > 0.0F && command.frequency < limit)) {
            return core::Result<void>::failure(invalid(
                "audio.command.frequency", "Frequency must be above 0 and below half the sample rate."));
        }
        if (!(command.amplitude >= 0.0F && command.amplitude <= 1.0F)) {
            return core::Result<void>::failure(
                invalid("audio.command.amplitude", "Amplitude must be between 0 and 1."));
        }
    } else if (command.type != AudioCommandType::stop_test_tone) {
        return core::Result<void>::failure(
            invalid("audio.command.type", "Unknown audio command."));
    }

    const auto tail = tail_.load(std::memory_order_relaxed);
    const auto next = (tail + 1) % queue_.size();
    if (next == head_.load(std::memory_order_acquire)) {
        return core::Result<void>::failure({core::ErrorCategory::internal,
            "audio.queue_full", "The audio command queue is full."});
    }
    queue_[tail] = command;
    tail_.store(next, std::memory_order_release);
    return core::Result<void>::success();
}

void AudioProcessor::render(std::span<float> samples) noexcept
{
    // The tail is read once, so a busy producer cannot extend this loop.
    const auto tail = tail_.load(std::memory_order_acquire);
    auto head = head_.load(std::memory_order_relaxed);
    while (head != tail) {
        const AudioCommand& command = queue_[head];
        if (command.type == AudioCommandType::start_test_tone) {
            step_ = static_cast<double>(command.frequency) / format_.sample_rate;
            amplitude_ = command.amplitude;
        } else {
            step_ = 0.0;
            amplitude_ = 0.0F;
            phase_ = 0.0;
        }
        head = (head + 1) % queue_.size();
    }
    head_.store(head, std::memory_order_release);

    const auto channels = static_cast<std::size_t>(format_.channels);
    const auto frames = samples.size() / channels;
    std::fill(samples.begin(), samples.end(), 0.0F);
    if (step_ > 0.0) {
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const auto value = static_cast<float>(
                std::sin(2.0 * std::numbers::pi * phase_)) * amplitude_;
            std::fill_n(samples.begin() + static_cast<std::ptrdiff_t>(frame * channels),
                        channels, value);
            phase_ += step_;
            phase_ -= std::floor(phase_);
        }
    }
    frames_.fetch_add(frames, std::memory_order_relaxed);
}

std::uint64_t AudioProcessor::frames_rendered() const noexcept
{
    return frames_.load(std::memory_order_relaxed);
}

AudioSystem::AudioSystem(std::unique_ptr<AudioBackend> backend)
    : backend_(backend ? std::move(backend) : make_sdl_audio_backend())
{
}

AudioSystem::~AudioSystem()
{
    shutdown();
}

core::Result<void> AudioSystem::initialize(const AudioConfig& config)
{
    if (processor_) {
        return core::Result<void>::failure({core::ErrorCategory::already_exists,
            "audio.already_initialized", "AudioSystem is already initialized."});
    }
    if (config.sample_rate != 0 && !valid_rate(config.sample_rate)) {
        return core::Result<void>::failure(invalid(
            "audio.config.sample_rate", "Sample rate must be 0 or from 8000 to 192000."));
    }
    if (config.channels != 0 && !valid_channels(config.channels)) {
        return core::Result<void>::failure(
            invalid("audio.config.channels", "Channels must be 0, 1 or 2."));
    }
    if (config.command_capacity == 0 || config.command_capacity > maximum_capacity) {
        return core::Result<void>::failure(invalid(
            "audio.config.command_capacity", "Command capacity must be from 1 to 4096."));
    }

    const auto opened = backend_->open({config.sample_rate, config.channels});
    if (!opened) {
        backend_->close();
        return core::Result<void>::failure(opened.error());
    }
    const AudioFormat format = opened.value();
    if (!valid_rate(format.sample_rate) || !valid_channels(format.channels)) {
        backend_->close();
        return core::Result<void>::failure({core::ErrorCategory::internal,
            "audio.format_unsupported", "The audio backend chose an unsupported format."});
    }

    processor_ = std::make_unique<AudioProcessor>(format, config.command_capacity);
    format_ = format;
    if (const auto started = backend_->start(*processor_); !started) {
        shutdown();
        return started;
    }
    return core::Result<void>::success();
}

void AudioSystem::shutdown() noexcept
{
    if (!processor_) {
        return;
    }
    backend_->close(); // Stops the callback before its state is destroyed.
    processor_.reset();
    format_ = {0, 0};
}

bool AudioSystem::is_initialized() const noexcept
{
    return processor_ != nullptr;
}

core::Result<void> AudioSystem::submit(const AudioCommand& command)
{
    if (!processor_) {
        return core::Result<void>::failure({core::ErrorCategory::internal,
            "audio.not_initialized", "AudioSystem is not initialized."});
    }
    return processor_->submit(command);
}

AudioFormat AudioSystem::format() const noexcept
{
    return format_;
}

std::uint64_t AudioSystem::frames_rendered() const noexcept
{
    return processor_ ? processor_->frames_rendered() : 0;
}

} // namespace retroforge::engine
