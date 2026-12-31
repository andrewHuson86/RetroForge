#include <retroforge/engine/audio.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace retroforge::engine {
namespace {

core::Error sdl_error(std::string code, std::string operation)
{
    const char* detail = SDL_GetError();
    if (detail != nullptr && detail[0] != '\0') {
        operation += ": ";
        operation += detail;
    }
    return {core::ErrorCategory::internal, std::move(code), std::move(operation)};
}

class SdlAudioBackend final : public AudioBackend {
public:
    ~SdlAudioBackend() override { close(); }

    core::Result<AudioFormat> open(AudioFormat requested) override
    {
        close();
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            return core::Result<AudioFormat>::failure(
                sdl_error("audio.sdl_init_failed", "SDL audio initialization failed"));
        }
        subsystem_ = true;

        AudioFormat format = requested;
        if (format.sample_rate == 0 || format.channels == 0) {
            SDL_AudioSpec device{};
            if (!SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &device, nullptr)) {
                const auto error = sdl_error("audio.device_unavailable", "No playback device");
                close();
                return core::Result<AudioFormat>::failure(error);
            }
            // Surround devices get stereo, which SDL maps to their speakers.
            if (format.sample_rate == 0) {
                format.sample_rate = std::clamp(device.freq, 8000, 192000);
            }
            if (format.channels == 0) {
                format.channels = std::clamp(device.channels, 1, 2);
            }
        }

        // SDL converts from this format to whatever the hardware uses.
        const SDL_AudioSpec spec{SDL_AUDIO_F32, format.channels, format.sample_rate};
        stream_ = SDL_OpenAudioDeviceStream(
            SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &SdlAudioBackend::feed, this);
        if (stream_ == nullptr) {
            const auto error = sdl_error("audio.open_failed", "Opening the audio device failed");
            close();
            return core::Result<AudioFormat>::failure(error);
        }
        channels_ = format.channels;
        return core::Result<AudioFormat>::success(format);
    }

    core::Result<void> start(AudioSource& source) override
    {
        if (stream_ == nullptr) {
            return core::Result<void>::failure({core::ErrorCategory::internal,
                "audio.not_open", "The audio device is not open."});
        }
        // The device is still paused, so the callback cannot be reading this.
        source_ = &source;
        if (!SDL_ResumeAudioStreamDevice(stream_)) {
            return core::Result<void>::failure(
                sdl_error("audio.start_failed", "Starting the audio device failed"));
        }
        return core::Result<void>::success();
    }

    void close() noexcept override
    {
        if (stream_ != nullptr) {
            SDL_DestroyAudioStream(stream_); // Waits for a running callback.
            stream_ = nullptr;
        }
        source_ = nullptr;
        if (subsystem_) {
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            subsystem_ = false;
        }
    }

private:
    // Runs on SDL's audio thread. Supplies only the amount SDL asks for.
    static void SDLCALL feed(void* user, SDL_AudioStream* stream, int needed, int) noexcept
    {
        auto& self = *static_cast<SdlAudioBackend*>(user);
        if (self.source_ == nullptr) {
            return;
        }
        const int frame_bytes = self.channels_ * static_cast<int>(sizeof(float));
        while (needed > 0) {
            const int buffer_bytes = static_cast<int>(sizeof(self.buffer_));
            // Rounded up to a whole frame; the buffer holds whole frames.
            const int bytes = std::min(
                buffer_bytes, (needed + frame_bytes - 1) / frame_bytes * frame_bytes);
            self.source_->render({self.buffer_.data(),
                                  static_cast<std::size_t>(bytes) / sizeof(float)});
            if (!SDL_PutAudioStreamData(stream, self.buffer_.data(), bytes)) {
                return;
            }
            needed -= bytes;
        }
    }

    SDL_AudioStream* stream_{};
    AudioSource* source_{};
    std::array<float, 1024> buffer_{};
    int channels_{};
    bool subsystem_{};
};

} // namespace

std::unique_ptr<AudioBackend> make_sdl_audio_backend()
{
    return std::make_unique<SdlAudioBackend>();
}

} // namespace retroforge::engine
