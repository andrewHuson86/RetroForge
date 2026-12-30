#include <retroforge/engine/dialogue.hpp>

#include "event_internal.hpp"

#include <algorithm>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;
using detail::event_error;
using detail::event_reject;

// Bytes of the first count UTF-8 characters.
std::size_t prefix(const std::string& text, std::uint64_t count) noexcept {
    std::size_t end = 0;
    for (; end < text.size() && count > 0; --count) {
        do {
            ++end;
        } while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80);
    }
    return end;
}

// Long enough to reveal any text, short enough not to overflow.
constexpr std::uint64_t longest_reveal_ms = 1'000'000'000;

} // namespace

Done DialogueRunner::bind_event_action() {
    return events_.set_handler("dialogue.start", [this](const ActionCall& call) {
        return detail::no_value(start(detail::argument<std::string>(call, "key"), call.actor));
    });
}

Done DialogueRunner::start(std::string_view key, const core::AssetId& actor,
                           const core::AssetId& source) {
    if (active()) return event_reject("dialogue.busy", "A dialogue is already running.");
    const auto found = core::find_dialogue_definition(registry_, key);
    if (!found) return Done::failure(found.error());
    const auto& definition = found.value();
    if (const auto valid = definition->validate(); !valid) return valid;
    if (const auto valid = core::check_dialogue_references(definition->data(), registry_); !valid) {
        return valid;
    }
    definition_ = definition;
    actor_ = actor;
    source_ = source;
    const auto* first = definition_->data().node(definition_->data().start);
    if (const auto started = run_event(first->event); !started) {
        definition_.reset();
        return Done::failure(started.error());
    }
    node_ = first;
    shown_ms_ = 0;
    skipped_ = false;
    return Done::success();
}

Done DialogueRunner::update(std::chrono::milliseconds elapsed) {
    if (elapsed.count() < 0) return event_reject("dialogue.time", "Time cannot go backwards.");
    if (active()) {
        const auto step = std::min<std::uint64_t>(elapsed.count(), longest_reveal_ms);
        shown_ms_ = std::min(shown_ms_ + step, longest_reveal_ms);
    }
    return Done::success();
}

std::string_view DialogueRunner::visible_text() const noexcept {
    if (!active()) return {};
    const std::string_view text = node_->text;
    const std::uint64_t speed = definition_->data().characters_per_second;
    if (speed == 0 || skipped_) return text;
    return text.substr(0, prefix(node_->text, shown_ms_ * speed / 1000));
}

bool DialogueRunner::revealed() const noexcept {
    return active() && visible_text().size() == node_->text.size();
}

const core::DialogueSpeaker* DialogueRunner::speaker() const noexcept {
    if (!active()) return nullptr;
    const auto found = definition_->data().speakers.find(node_->speaker);
    return found == definition_->data().speakers.end() ? nullptr : &found->second;
}

std::optional<core::AssetId> DialogueRunner::portrait() const noexcept {
    if (!active()) return std::nullopt;
    if (node_->portrait) return node_->portrait;
    const auto* who = speaker();
    return who ? who->portrait : std::nullopt;
}

core::Result<std::vector<const core::DialogueChoice*>> DialogueRunner::choices() const {
    using Offered = core::Result<std::vector<const core::DialogueChoice*>>;
    std::vector<const core::DialogueChoice*> offered;
    if (!revealed()) return Offered::success(std::move(offered));
    for (const auto& choice : node_->choices) {
        if (choice.condition) {
            const auto met = events_.check(*choice.condition, actor_, {});
            if (!met) return Offered::failure(met.error());
            if (!met.value()) continue;
        }
        offered.push_back(&choice);
    }
    return Offered::success(std::move(offered));
}

Done DialogueRunner::advance() {
    if (!active()) return event_reject("dialogue.inactive", "No dialogue is running.");
    if (!revealed()) {
        skipped_ = true;
        return Done::success();
    }
    const auto offered = choices();
    if (!offered) return Done::failure(offered.error());
    if (!offered.value().empty()) {
        return event_reject("dialogue.choice_needed", "A choice has to be made.");
    }
    for (const auto& branch : node_->branches) {
        const auto met = events_.check(branch.condition, actor_, {});
        if (!met) return Done::failure(met.error());
        if (met.value()) return move(branch.next, std::nullopt);
    }
    return move(node_->next, std::nullopt);
}

Done DialogueRunner::choose(std::string_view choice) {
    const auto offered = choices();
    if (!offered) return Done::failure(offered.error());
    for (const auto* entry : offered.value()) {
        if (entry->id == choice) return move(entry->next, entry->event);
    }
    return event_reject("dialogue.no_choice", "That choice is not offered.");
}

core::Result<std::optional<ExecutionId>> DialogueRunner::run_event(
    const std::optional<core::AssetId>& event) {
    if (!event) return core::Result<std::optional<ExecutionId>>::success(std::nullopt);
    EventRequest request;
    request.event = {core::DefinitionScope::asset, *event};
    request.actor = actor_;
    return events_.start(std::move(request));
}

Done DialogueRunner::move(const std::string& next, const std::optional<core::AssetId>& event) {
    const auto taken = run_event(event);
    if (!taken) return Done::failure(taken.error());
    if (next.empty()) {
        core::EventValue key = definition_->data().key;
        GameplayNotification done{core::TriggerCategory::dialogue_completed, actor_, {{"key", key}}};
        if (!source_.is_null()) done.fields.emplace("source_id", source_);
        // Inactive first, so what completion starts can open the next dialogue.
        cancel();
        events_.publish(done);
        return Done::success();
    }
    const auto* following = definition_->data().node(next);
    if (const auto entered = run_event(following->event); !entered) {
        // Both events are queued or neither is.
        if (taken.value()) events_.cancel(*taken.value());
        return Done::failure(entered.error());
    }
    node_ = following;
    shown_ms_ = 0;
    skipped_ = false;
    return Done::success();
}

} // namespace retroforge::engine
