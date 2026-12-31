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
constexpr std::size_t maximum_voices = 256;
constexpr std::size_t block_frames = 256; // The longest piece mixed at once.

core::Error invalid(std::string code, std::string message)
{
    return {core::ErrorCategory::invalid_argument, std::move(code), std::move(message)};
}

bool valid_rate(int rate) { return rate >= minimum_rate && rate <= maximum_rate; }
bool valid_channels(int channels) { return channels >= 1 && channels <= maximum_channels; }

// Written so that NaN fails.
bool valid_volume(float volume) { return volume >= 0.0F && volume <= 1.0F; }
bool valid_pan(float pan) { return pan >= -1.0F && pan <= 1.0F; }
bool valid_bus(AudioBus bus) { return static_cast<std::size_t>(bus) < audio_bus_count; }

core::Result<void> bad(std::string code, std::string message)
{
    return core::Result<void>::failure(invalid(std::move(code), std::move(message)));
}

core::Result<void> bad_volume() { return bad("audio.volume", "Volume must be between 0 and 1."); }
core::Result<void> bad_pan() { return bad("audio.pan", "Pan must be between -1 and 1."); }
core::Result<void> bad_bus() { return bad("audio.bus", "Unknown audio bus."); }

core::Error missing_sample()
{
    return {core::ErrorCategory::not_found, "audio.sample_not_loaded",
            "The sample id does not name a loaded sample."};
}

} // namespace

AudioProcessor::AudioProcessor(AudioFormat format, std::size_t command_capacity,
                               std::size_t max_voices, std::uint64_t last_id)
    : format_(format), queue_(command_capacity), last_id_(last_id),
      voices_(max_voices), playing_(max_voices)
{
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    scratch_.resize(block_frames * static_cast<std::size_t>(format.channels));
    processors_.reserve(audio_bus_count);
    for (std::size_t i = 0; i < audio_bus_count; ++i) {
        processors_.emplace_back(format.sample_rate, format.channels);
    }
}

core::Result<void> AudioProcessor::push(const Message& message)
{
    const auto written = written_.load(std::memory_order_relaxed);
    if (written - read_.load(std::memory_order_acquire) == queue_.size()) {
        return core::Result<void>::failure({core::ErrorCategory::internal,
            "audio.queue_full", "The audio command queue is full."});
    }
    queue_[written % queue_.size()] = message;
    written_.store(written + 1, std::memory_order_release);
    return core::Result<void>::success();
}

core::Result<void> AudioProcessor::submit(const AudioCommand& command)
{
    collect();
    if (command.type == AudioCommandType::stop_test_tone) {
        return push({.op = Op::tone_off});
    }
    if (command.type != AudioCommandType::start_test_tone) {
        return bad("audio.command.type", "Unknown audio command.");
    }
    // Written so that NaN fails.
    const float limit = static_cast<float>(format_.sample_rate) / 2.0F;
    if (!(command.frequency > 0.0F && command.frequency < limit)) {
        return bad("audio.command.frequency",
                   "Frequency must be above 0 and below half the sample rate.");
    }
    if (!valid_volume(command.amplitude)) {
        return bad("audio.command.amplitude", "Amplitude must be between 0 and 1.");
    }
    return push({.op = Op::tone_on, .params = {.volume = command.amplitude},
                 .frequency = command.frequency});
}

core::Result<SampleId> AudioProcessor::load_sample(AudioSample sample)
{
    collect();
    const bool shaped = valid_rate(sample.sample_rate) && valid_channels(sample.channels) &&
        !sample.data.empty() &&
        sample.data.size() % static_cast<std::size_t>(sample.channels) == 0;
    if (!shaped || !std::all_of(sample.data.begin(), sample.data.end(),
                                [](float value) { return value >= -1.0F && value <= 1.0F; })) {
        return core::Result<SampleId>::failure(invalid("audio.sample_invalid",
            "A sample needs a rate from 8000 to 192000, 1 or 2 channels and "
            "whole frames of values from -1 to 1."));
    }
    const auto id = ++last_id_;
    samples_.push_back({id, std::make_unique<const AudioSample>(std::move(sample)), 0});
    return core::Result<SampleId>::success({id});
}

core::Result<void> AudioProcessor::unload_sample(SampleId id)
{
    collect();
    for (auto& stored : samples_) {
        if (stored.id == id.value && stored.free_after == 0) {
            const auto sent = push({.op = Op::unload, .sample = stored.sample.get()});
            if (sent) {
                stored.free_after = written_.load(std::memory_order_relaxed);
            }
            return sent;
        }
    }
    return core::Result<void>::failure(missing_sample());
}

// Once render() has applied an unload message it holds no pointer to the data,
// and no later message can name it.
void AudioProcessor::collect() noexcept
{
    const auto read = read_.load(std::memory_order_acquire);
    std::erase_if(samples_, [read](const Stored& stored) {
        return stored.free_after != 0 && stored.free_after <= read;
    });
    std::erase_if(songs_, [read](const StoredSong& stored) {
        return stored.free_after != 0 && stored.free_after <= read;
    });
}

std::size_t AudioProcessor::resident_samples() noexcept
{
    collect();
    return samples_.size();
}

core::Result<VoiceId> AudioProcessor::play(SampleId sample, const VoiceParams& params)
{
    collect();
    core::Result<void> checked = core::Result<void>::success();
    if (!valid_bus(params.bus)) checked = bad_bus();
    else if (!valid_volume(params.volume)) checked = bad_volume();
    else if (!valid_pan(params.pan)) checked = bad_pan();
    if (!checked) {
        return core::Result<VoiceId>::failure(checked.error());
    }
    for (const auto& stored : samples_) {
        if (stored.id == sample.value && stored.free_after == 0) {
            const auto id = last_id_ + 1;
            const auto sent = push({.op = Op::play, .voice = id,
                                    .sample = stored.sample.get(), .params = params});
            if (!sent) {
                return core::Result<VoiceId>::failure(sent.error());
            }
            last_id_ = id;
            return core::Result<VoiceId>::success({id});
        }
    }
    return core::Result<VoiceId>::failure(missing_sample());
}

core::Result<VoiceId> AudioProcessor::play_note(const core::InstrumentData& instrument,
                                                const SynthNote& note, const VoiceParams& params)
{
    collect();
    core::Result<void> checked = core::validate_instrument(instrument);
    const float limit = static_cast<float>(format_.sample_rate) / 2.0F;
    // Written so that NaN fails.
    if (!checked) {}
    else if (!(note.frequency > 0.0F && note.frequency < limit)) {
        checked = bad("audio.note.frequency",
                      "Frequency must be above 0 and below half the sample rate.");
    } else if (note.gate_ms == 0 || note.gate_ms > core::max_synth_time_ms) {
        checked = bad("audio.note.gate", "A note must last from 1 to 10000 ms.");
    } else if (!(note.slide_semitones >= -48.0F && note.slide_semitones <= 48.0F)) {
        checked = bad("audio.note.slide", "Slide must be from -48 to 48 semitones.");
    } else if (!valid_bus(params.bus)) checked = bad_bus();
    else if (!valid_volume(params.volume)) checked = bad_volume();
    else if (!valid_pan(params.pan)) checked = bad_pan();
    else if (params.loop) checked = bad("audio.note.loop", "A note cannot loop.");
    if (!checked) {
        return core::Result<VoiceId>::failure(checked.error());
    }
    const auto id = last_id_ + 1;
    const auto sent = push({.op = Op::play, .voice = id, .params = params,
                            .instrument = instrument, .note = note});
    if (!sent) {
        return core::Result<VoiceId>::failure(sent.error());
    }
    last_id_ = id;
    return core::Result<VoiceId>::success({id});
}

core::Result<void> AudioProcessor::push_voice(Op op, VoiceId voice, VoiceParams params)
{
    collect();
    if (voice.value == 0) {
        return bad("audio.voice", "The voice id is invalid.");
    }
    return push({.op = op, .voice = voice.value, .params = params});
}

core::Result<void> AudioProcessor::stop(VoiceId voice) { return push_voice(Op::stop, voice); }
core::Result<void> AudioProcessor::pause(VoiceId voice) { return push_voice(Op::pause, voice); }
core::Result<void> AudioProcessor::resume(VoiceId voice) { return push_voice(Op::resume, voice); }
core::Result<void> AudioProcessor::restart(VoiceId voice) { return push_voice(Op::restart, voice); }

core::Result<void> AudioProcessor::set_voice_volume(VoiceId voice, float volume)
{
    if (!valid_volume(volume)) return bad_volume();
    return push_voice(Op::voice_volume, voice, {.volume = volume});
}

core::Result<void> AudioProcessor::set_voice_pan(VoiceId voice, float pan)
{
    if (!valid_pan(pan)) return bad_pan();
    return push_voice(Op::voice_pan, voice, {.pan = pan});
}

core::Result<void> AudioProcessor::set_voice_rate(VoiceId voice, float rate)
{
    // Written so that NaN fails.
    if (!(rate >= 0.25F && rate <= 4.0F)) {
        return bad("audio.rate", "Rate must be from 0.25 to 4.");
    }
    collect();
    if (voice.value == 0) return bad("audio.voice", "The voice id is invalid.");
    return push({.op = Op::voice_rate, .voice = voice.value, .amount = rate});
}

core::Result<void> AudioProcessor::set_bus_effects(AudioBus bus, const BusEffects& effects)
{
    if (!valid_bus(bus)) return bad_bus();
    if (const auto valid = validate_bus_effects(effects); !valid) return valid;
    collect();
    return push({.op = Op::bus_effects, .params = {.bus = bus}, .effects = effects});
}

core::Result<void> AudioProcessor::stop_all()
{
    collect();
    return push({.op = Op::stop_all});
}

core::Result<void> AudioProcessor::set_bus_volume(AudioBus bus, float volume)
{
    if (!valid_bus(bus)) return bad_bus();
    if (!valid_volume(volume)) return bad_volume();
    collect();
    return push({.op = Op::bus_volume, .params = {.bus = bus, .volume = volume}});
}

core::Result<void> AudioProcessor::set_bus_pan(AudioBus bus, float pan)
{
    if (!valid_bus(bus)) return bad_bus();
    if (!valid_pan(pan)) return bad_pan();
    collect();
    return push({.op = Op::bus_pan, .params = {.bus = bus, .pan = pan}});
}

core::Result<void> AudioProcessor::set_bus_muted(AudioBus bus, bool muted)
{
    if (!valid_bus(bus)) return bad_bus();
    collect();
    return push({.op = Op::bus_mute, .params = {.bus = bus, .volume = muted ? 0.0F : 1.0F}});
}

core::Result<void> AudioProcessor::set_master_volume(float volume)
{
    if (!valid_volume(volume)) return bad_volume();
    collect();
    return push({.op = Op::master_volume, .params = {.volume = volume}});
}

// A free voice, or the one a sound of this priority replaces. Null if rejected.
AudioProcessor::Voice* AudioProcessor::claim_voice(int priority) noexcept
{
    Voice* target = nullptr;
    for (auto& voice : voices_) {
        if (voice.id == 0) {
            target = &voice;
            break;
        }
        if (target == nullptr || voice.params.priority < target->params.priority ||
            (voice.params.priority == target->params.priority && voice.order < target->order)) {
            target = &voice;
        }
    }
    if (target->id != 0 && target->params.priority > priority) {
        rejected_.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }
    return target;
}

void AudioProcessor::start_voice(const Message& message) noexcept
{
    Voice* target = claim_voice(message.params.priority);
    if (target == nullptr) return;
    *target = {message.voice, message.sample, message.params};
    target->order = ++started_;
    if (message.sample == nullptr) {
        target->synth.start(message.instrument, message.note, format_.sample_rate);
    }
}

void AudioProcessor::apply(const Message& message) noexcept
{
    auto& bus = buses_[static_cast<std::size_t>(message.params.bus)];
    switch (message.op) {
    case Op::tone_on:
        step_ = static_cast<double>(message.frequency) / format_.sample_rate;
        amplitude_ = message.params.volume;
        return;
    case Op::tone_off:
        step_ = 0.0;
        amplitude_ = 0.0F;
        phase_ = 0.0;
        return;
    case Op::play: start_voice(message); return;
    case Op::stop_all:
        for (auto& voice : voices_) voice = {};
        apply_music({.op = Op::stop_music});
        return;
    case Op::bus_effects:
        processors_[static_cast<std::size_t>(message.params.bus)].set(message.effects);
        return;
    case Op::play_music:
    case Op::pause_music:
    case Op::resume_music:
    case Op::stop_music:
    case Op::music_tempo:
    case Op::unload_song:
    case Op::cancel_transition:
    case Op::music_fade:
    case Op::music_fade_out:
    case Op::music_rate:
    case Op::music_pitch:
    case Op::music_loop:
        apply_music(message);
        return;
    case Op::unload:
        for (auto& voice : voices_) {
            if (voice.sample == message.sample) voice = {};
        }
        return;
    case Op::bus_volume: bus.volume = message.params.volume; return;
    case Op::bus_pan: bus.pan = message.params.pan; return;
    case Op::bus_mute: bus.muted = message.params.volume == 0.0F; return;
    case Op::master_volume: master_ = message.params.volume; return;
    default: break;
    }
    for (auto& voice : voices_) {
        if (voice.id != message.voice) continue;
        if (message.op == Op::stop) voice = {};
        else if (message.op == Op::pause) voice.paused = true;
        else if (message.op == Op::resume) voice.paused = false;
        else if (message.op == Op::restart) {
            voice.position = 0.0;
            if (voice.sample == nullptr) voice.synth.restart();
        }
        else if (message.op == Op::voice_rate) voice.rate = message.amount;
        else if (message.op == Op::voice_volume) voice.params.volume = message.params.volume;
        else if (message.op == Op::voice_pan) voice.params.pan = message.params.pan;
        return;
    }
}

float AudioProcessor::Ramp::at(std::size_t offset) const noexcept
{
    const auto frame = done + offset;
    if (frame >= length) return to;
    return from + (to - from) *
        static_cast<float>(static_cast<double>(frame) / static_cast<double>(length));
}

// offset counts frames into the piece being mixed. On a bus with effects, mute
// and master volume are applied after them.
AudioProcessor::Gains AudioProcessor::gains(const Voice& voice, std::size_t offset) const noexcept
{
    const auto index = static_cast<std::size_t>(voice.params.bus);
    const Bus& bus = buses_[index];
    float gain = voice.params.volume * bus.volume;
    if (!processors_[index].active()) gain *= bus.muted ? 0.0F : master_;
    if (voice.deck != 0) gain *= decks_[voice.deck - 1].gain.at(offset);
    // Balance: panning one way turns down the other side.
    return {gain,
            gain * std::min(1.0F, 1.0F - voice.params.pan) * std::min(1.0F, 1.0F - bus.pan),
            gain * std::min(1.0F, 1.0F + voice.params.pan) * std::min(1.0F, 1.0F + bus.pan)};
}

// Muted notes keep advancing.
void AudioProcessor::mix_note(Voice& voice, std::span<float> samples) noexcept
{
    const auto output = static_cast<std::size_t>(format_.channels);
    double pitch = voice.rate;
    bool fading = false;
    if (voice.deck != 0) {
        const Transport& deck = decks_[voice.deck - 1];
        pitch *= deck.rate * std::pow(2.0, deck.semitones / 12.0);
        fading = deck.gain.done < deck.gain.length;
    }
    auto [gain, left, right] = gains(voice, 0);
    for (std::size_t at = 0; at < samples.size(); at += output) {
        if (fading) {
            const auto now = gains(voice, at / output);
            gain = now.mono;
            left = now.left;
            right = now.right;
        }
        const float value = voice.synth.next(pitch);
        if (output == 2) {
            samples[at] += value * left;
            samples[at + 1] += value * right;
        } else {
            samples[at] += value * gain;
        }
        if (voice.synth.finished()) {
            voice = {};
            return;
        }
    }
}

// Linear interpolation. Muted voices keep advancing.
void AudioProcessor::mix(Voice& voice, std::span<float> samples) noexcept
{
    const AudioSample& sample = *voice.sample;
    const auto source = static_cast<std::size_t>(sample.channels);
    const auto output = static_cast<std::size_t>(format_.channels);
    const auto length = sample.data.size() / source;
    const double step =
        static_cast<double>(sample.sample_rate) / format_.sample_rate * voice.rate;
    const auto [gain, left, right] = gains(voice, 0);

    for (std::size_t at = 0; at < samples.size(); at += output) {
        const auto index = static_cast<std::size_t>(voice.position);
        const auto blend = static_cast<float>(voice.position - static_cast<double>(index));
        auto next = index + 1;
        if (next == length) next = voice.params.loop ? 0 : index;
        const auto read = [&](std::size_t channel) {
            const float from = sample.data[index * source + channel];
            const float to = sample.data[next * source + channel];
            return from + (to - from) * blend;
        };
        const float first = read(0);
        const float second = source == 2 ? read(1) : first;
        if (output == 2) {
            samples[at] += first * left;
            samples[at + 1] += second * right;
        } else {
            samples[at] += (first + second) * 0.5F * gain;
        }
        voice.position += step;
        if (voice.position >= static_cast<double>(length)) {
            if (!voice.params.loop) {
                voice = {};
                return;
            }
            voice.position = std::fmod(voice.position, static_cast<double>(length));
        }
    }
}

void AudioProcessor::render(std::span<float> samples) noexcept
{
    // The count is read once, so a busy producer cannot extend this loop.
    const auto written = written_.load(std::memory_order_acquire);
    auto read = read_.load(std::memory_order_relaxed);
    while (read != written) {
        apply(queue_[read % queue_.size()]);
        ++read;
    }
    read_.store(read, std::memory_order_release);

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
    // Mixed in pieces, so notes start and end on their exact frame.
    for (std::size_t done = 0; done < frames;) {
        const auto count = sequence(std::min(frames - done, block_frames));
        const auto block = samples.subspan(done * channels, count * channels);
        const auto mix_bus = [this](std::size_t bus, std::span<float> target) {
            for (auto& voice : voices_) {
                if (voice.id == 0 || voice.paused ||
                    static_cast<std::size_t>(voice.params.bus) != bus) continue;
                if (voice.deck != 0 && decks_[voice.deck - 1].state == MusicState::paused) {
                    continue;
                }
                if (voice.sample != nullptr) mix(voice, target);
                else mix_note(voice, target);
            }
        };
        for (std::size_t bus = 0; bus < audio_bus_count; ++bus) {
            if (!processors_[bus].active()) {
                mix_bus(bus, block);
                continue;
            }
            const auto wet = std::span<float>(scratch_).first(block.size());
            std::fill(wet.begin(), wet.end(), 0.0F);
            mix_bus(bus, wet);
            processors_[bus].process(wet);
            const float level = buses_[bus].muted ? 0.0F : master_;
            for (std::size_t i = 0; i < block.size(); ++i) block[i] += wet[i] * level;
        }
        advance(count);
        done += count;
    }
    for (std::size_t i = 0; i < voices_.size(); ++i) {
        playing_[i].store(voices_[i].id, std::memory_order_relaxed);
    }
    Transport& transport = decks_[current_];
    if (transport.state != MusicState::stopped) {
        transport.position = static_cast<std::uint32_t>(std::max(0.0, transport.anchor +
            static_cast<double>(transport.elapsed) / transport.frames_per_tick));
    }
    music_position_.store(transport.position, std::memory_order_relaxed);
    music_state_.store(transport.state, std::memory_order_relaxed);
    transition_pending_.store(pending_.song != nullptr, std::memory_order_relaxed);
    for (float& value : samples) {
        value = std::clamp(value, -1.0F, 1.0F);
    }
    frames_.fetch_add(frames, std::memory_order_relaxed);
}

bool AudioProcessor::voice_active(VoiceId voice) const noexcept
{
    return voice.value != 0 && std::any_of(playing_.begin(), playing_.end(),
        [voice](const auto& id) { return id.load(std::memory_order_relaxed) == voice.value; });
}

std::size_t AudioProcessor::active_voices() const noexcept
{
    return static_cast<std::size_t>(std::count_if(playing_.begin(), playing_.end(),
        [](const auto& id) { return id.load(std::memory_order_relaxed) != 0; }));
}

std::uint64_t AudioProcessor::rejected_voices() const noexcept
{
    return rejected_.load(std::memory_order_relaxed);
}

std::uint64_t AudioProcessor::last_id() const noexcept
{
    return last_id_;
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

    if (config.max_voices == 0 || config.max_voices > maximum_voices) {
        return core::Result<void>::failure(
            invalid("audio.config.max_voices", "Voice limit must be from 1 to 256."));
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

    processor_ = std::make_unique<AudioProcessor>(
        format, config.command_capacity, config.max_voices, last_id_);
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
    last_id_ = processor_->last_id();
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

AudioProcessor* AudioSystem::mixer() noexcept
{
    return processor_.get();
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
