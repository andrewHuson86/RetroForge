#include <retroforge/engine/sequence.hpp>

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/engine/animation.hpp>

#include "event_internal.hpp"

#include <algorithm>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;
using detail::event_reject;
using std::chrono::milliseconds;

// Far longer than any scene needs, short enough not to overflow.
constexpr std::uint64_t longest_scene_ms = 1'000'000'000;

std::string_view shown_text(const core::SequenceElement& element, std::uint64_t ms,
                            bool all) noexcept {
    const std::string_view text = element.text;
    if (all || element.characters_per_second == 0) return text;
    const std::uint64_t since = ms > element.start_ms ? ms - element.start_ms : 0;
    return text.substr(0, detail::prefix(element.text,
                                         since * element.characters_per_second / 1000));
}

} // namespace

Done SequencePlayer::bind_event_action() {
    return events_.set_handler("sequence.start", [this](const ActionCall& call) {
        return detail::no_value(start(detail::argument<std::string>(call, "key"), call.actor));
    });
}

Done SequencePlayer::start(std::string_view key, const core::AssetId& actor) {
    if (active()) return event_reject("sequence.busy", "A sequence is already playing.");
    const auto found = core::find_sequence_definition(registry_, key);
    if (!found) return Done::failure(found.error());
    const auto& definition = found.value();
    if (const auto valid = definition->validate(); !valid) return valid;
    if (const auto valid = core::check_sequence_references(definition->data(), registry_); !valid) {
        return valid;
    }
    for (const auto& scene : definition->data().scenes) {
        if ((!scene.dialogue.empty() && !dialogue_) || (scene.camera && !camera_)) {
            return event_reject("sequence.unsupported",
                                "The sequence needs a dialogue runner or a camera.");
        }
    }
    definition_ = definition;
    actor_ = actor;
    camera_target_.reset();
    if (const auto entered = enter(0); !entered) {
        definition_.reset();
        return entered;
    }
    return Done::success();
}

core::Result<std::optional<ExecutionId>> SequencePlayer::run_event(
    const std::optional<core::AssetId>& event) {
    if (!event) return core::Result<std::optional<ExecutionId>>::success(std::nullopt);
    EventRequest request;
    request.event = {core::DefinitionScope::asset, *event};
    request.actor = actor_;
    return events_.start(std::move(request));
}

// Changes nothing on failure.
Done SequencePlayer::enter(std::size_t index) {
    const auto& scene = definition_->data().scenes[index];
    const auto event = run_event(scene.event);
    if (!event) return Done::failure(event.error());
    if (!scene.dialogue.empty()) {
        if (const auto talking = dialogue_->start(scene.dialogue, actor_); !talking) {
            if (event.value()) events_.cancel(*event.value());
            return talking;
        }
    }
    index_ = index;
    conversation_ = scene.dialogue.empty() ? 0 : dialogue_->conversation();
    time_ms_ = 0;
    revealed_ = false;
    if (scene.camera) {
        camera_target_ = core::Vec2f{static_cast<float>(scene.camera->center.x),
                                     static_cast<float>(scene.camera->center.y)};
        if (scene.camera->transition_ms == 0) {
            camera_->snap(*camera_target_);
        } else {
            camera_->start_transition(milliseconds{scene.camera->transition_ms});
        }
    }
    return Done::success();
}

Done SequencePlayer::next() {
    if (index_ + 1 < definition_->data().scenes.size()) return enter(index_ + 1);
    finish();
    return Done::success();
}

void SequencePlayer::finish() {
    core::EventValue key = definition_->data().key;
    const GameplayNotification done{
        core::TriggerCategory::sequence_completed, actor_, {{"key", key}}};
    // Inactive first, so what completion starts can play the next sequence.
    cancel();
    events_.publish(done);
}

void SequencePlayer::pass(std::uint64_t ms) noexcept {
    time_ms_ = std::min(time_ms_ + ms, longest_scene_ms);
    if (camera_target_) camera_->update(camera_target_, milliseconds{ms});
}

Done SequencePlayer::update(milliseconds elapsed) {
    if (elapsed.count() < 0) return event_reject("sequence.time", "Time cannot go backwards.");
    auto left = std::min<std::uint64_t>(elapsed.count(), longest_scene_ms);
    while (active()) {
        const auto& current = *scene();
        const bool waiting = talking() || (current.duration_ms == 0 && current.dialogue.empty());
        if (waiting) {
            pass(left);
            break;
        }
        const std::uint64_t need =
            current.duration_ms > time_ms_ ? current.duration_ms - time_ms_ : 0;
        const auto step = std::min(left, need);
        pass(step);
        left -= step;
        if (step < need) break;
        if (const auto moved = next(); !moved) return moved;
    }
    return Done::success();
}

bool SequencePlayer::settled() const noexcept {
    if (revealed_) return true;
    const auto& current = *scene();
    if (time_ms_ < current.transition_ms) return false;
    return std::all_of(current.elements.begin(), current.elements.end(), [&](const auto& element) {
        return time_ms_ >= std::uint64_t{element.start_ms} + element.move_ms &&
               shown_text(element, time_ms_, false).size() == element.text.size();
    });
}

Done SequencePlayer::advance() {
    if (!active()) return event_reject("sequence.inactive", "No sequence is playing.");
    if (!settled()) {
        revealed_ = true;
        return Done::success();
    }
    if (scene()->duration_ms != 0 || !scene()->dialogue.empty()) {
        return event_reject("sequence.not_waiting", "The scene is not waiting for input.");
    }
    return next();
}

Done SequencePlayer::skip() {
    if (!active()) return event_reject("sequence.inactive", "No sequence is playing.");
    if (!skippable()) return event_reject("sequence.not_skippable", "This cannot be skipped.");
    const auto started = run_event(definition_->data().skip_event);
    if (!started) return Done::failure(started.error());
    stop_dialogue();
    finish();
    return Done::success();
}

bool SequencePlayer::talking() const noexcept {
    return conversation_ != 0 && dialogue_->conversation() == conversation_;
}

void SequencePlayer::stop_dialogue() noexcept {
    if (active() && talking()) dialogue_->cancel();
}

void SequencePlayer::cancel() noexcept {
    // A conversation the sequence opened does not outlive it.
    stop_dialogue();
    definition_.reset();
    camera_target_.reset();
}

bool SequencePlayer::skippable() const noexcept {
    return active() && definition_->data().skippable;
}

bool SequencePlayer::blocks_input() const noexcept {
    return active() && definition_->data().block_input;
}

const core::SequenceScene* SequencePlayer::scene() const noexcept {
    return active() ? &definition_->data().scenes[index_] : nullptr;
}

float SequencePlayer::fade() const noexcept {
    if (!active()) return 0.0F;
    const auto length = scene()->transition_ms;
    if (revealed_ || time_ms_ >= length) return 1.0F;
    return static_cast<float>(time_ms_) / static_cast<float>(length);
}

std::vector<SequenceElementView> SequencePlayer::elements() const {
    std::vector<SequenceElementView> views;
    if (!active()) return views;
    for (const auto& element : scene()->elements) {
        if (!revealed_ && time_ms_ < element.start_ms) continue;
        const std::uint64_t since = time_ms_ > element.start_ms ? time_ms_ - element.start_ms : 0;
        SequenceElementView view;
        view.element = &element;
        view.position = {static_cast<float>(element.position.x),
                         static_cast<float>(element.position.y)};
        if (element.move_to) {
            const float part = revealed_ || since >= element.move_ms
                                   ? 1.0F
                                   : static_cast<float>(since) /
                                         static_cast<float>(element.move_ms);
            view.position.x += (static_cast<float>(element.move_to->x) - view.position.x) * part;
            view.position.y += (static_cast<float>(element.move_to->y) - view.position.y) * part;
        }
        view.text = shown_text(element, time_ms_, revealed_);
        if (element.type == core::SequenceElementType::animation) {
            const auto found = registry_.find(*element.asset);
            if (found) {
                AnimationController animation;
                if (animation.start(std::dynamic_pointer_cast<const core::AnimationDefinition>(
                        found.value()))) {
                    animation.update(milliseconds{since});
                    view.sprite = animation.sprite_id();
                }
            }
        } else {
            view.sprite = element.asset;
        }
        views.push_back(view);
    }
    return views;
}

} // namespace retroforge::engine
