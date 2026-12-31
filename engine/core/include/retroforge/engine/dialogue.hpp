#pragma once

#include <retroforge/core/dialogue_definition.hpp>
#include <retroforge/engine/event_interpreter.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// Plays one dialogue at a time, without drawing it. Node and choice events are
// queued on the interpreter and run at its next update; conditions are tested
// when asked for, so they see what those events changed. Completion publishes
// dialogue_completed with "key" and "source_id". A conversation is not saved.
// The registry and interpreter must outlive the runner. Not thread safe.
class DialogueRunner {
public:
    DialogueRunner(const core::AssetRegistry& registry, EventInterpreter& events)
        : registry_(registry), events_(events) {}
    DialogueRunner(const DialogueRunner&) = delete;
    DialogueRunner& operator=(const DialogueRunner&) = delete;

    // Makes the interpreter's dialogue.start action use this runner, which must
    // then outlive the interpreter's updates. The action does not wait for the
    // dialogue to end. It fails while another dialogue is running.
    [[nodiscard]] core::Result<void> bind_event_action();

    // source is who is talked to, such as an NPC; null if nobody.
    [[nodiscard]] core::Result<void> start(std::string_view key, const core::AssetId& actor,
                                           const core::AssetId& source = {});

    // Advances the text reveal.
    [[nodiscard]] core::Result<void> update(std::chrono::milliseconds elapsed);

    // Reveals the rest of the text; once revealed, follows the branches or next.
    // Fails while a choice is offered.
    [[nodiscard]] core::Result<void> advance();
    // Needs fully revealed text and a visible choice.
    [[nodiscard]] core::Result<void> choose(std::string_view choice);
    // Ends without publishing completion. Queued events still run.
    void cancel() noexcept { definition_.reset(); node_ = nullptr; }

    [[nodiscard]] bool active() const noexcept { return node_ != nullptr; }
    // Differs for every started conversation; zero when nothing is running.
    [[nodiscard]] std::uint64_t conversation() const noexcept { return node_ ? started_ : 0; }
    // Null when nothing is running. Valid until the conversation moves on.
    [[nodiscard]] const core::DialogueNode* node() const noexcept { return node_; }
    [[nodiscard]] const core::DialogueSpeaker* speaker() const noexcept;
    [[nodiscard]] std::optional<core::AssetId> portrait() const noexcept;
    // The revealed part of the text, cut between UTF-8 characters.
    [[nodiscard]] std::string_view visible_text() const noexcept;
    [[nodiscard]] bool revealed() const noexcept;
    // The choices whose conditions hold, in order; empty until revealed.
    [[nodiscard]] core::Result<std::vector<const core::DialogueChoice*>> choices() const;

private:
    [[nodiscard]] core::Result<std::optional<ExecutionId>> run_event(
        const std::optional<core::AssetId>& event);
    // Follows next; optionally starts the event of the choice taken.
    [[nodiscard]] core::Result<void> move(const std::string& next,
                                          const std::optional<core::AssetId>& event);

    const core::AssetRegistry& registry_;
    EventInterpreter& events_;
    std::shared_ptr<const core::DialogueDefinition> definition_;
    const core::DialogueNode* node_{};
    core::AssetId actor_{};
    core::AssetId source_{};
    std::uint64_t shown_ms_{}; // Time the current text has been revealing.
    bool skipped_{};
    std::uint64_t started_{}; // Conversations started so far.
};

} // namespace retroforge::engine
