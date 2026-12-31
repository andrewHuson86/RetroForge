#pragma once

#include <retroforge/core/sequence_definition.hpp>
#include <retroforge/engine/camera.hpp>
#include <retroforge/engine/dialogue.hpp>

#include <chrono>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// A visible element, as it is now. Drawing it is the game's job.
struct SequenceElementView {
    const core::SequenceElement* element{};
    core::Vec2f position;
    std::optional<core::AssetId> sprite; // The sprite or texture to draw.
    std::string_view text;               // The revealed part.
};

// Plays one sequence at a time, without drawing it or playing its audio. Scene
// events are queued on the interpreter and run at its next update. The end,
// played or skipped, publishes sequence_completed with "key". Playback is not
// saved. The game stops player control while blocks_input() is true.
//
// The registry, interpreter, dialogue runner and camera must outlive this. The
// runner and camera may be null; then a sequence that needs one cannot start.
// The game updates and advances the runner. From the first scene with a camera
// until the end, this moves the camera and the game must not. Not thread safe.
class SequencePlayer {
public:
    SequencePlayer(const core::AssetRegistry& registry, EventInterpreter& events,
                   DialogueRunner* dialogue = nullptr, Camera* camera = nullptr)
        : registry_(registry), events_(events), dialogue_(dialogue), camera_(camera) {}
    SequencePlayer(const SequencePlayer&) = delete;
    SequencePlayer& operator=(const SequencePlayer&) = delete;

    // Makes the interpreter's sequence.start action use this player, which must
    // then outlive the interpreter's updates. The action does not wait.
    [[nodiscard]] core::Result<void> bind_event_action();

    [[nodiscard]] core::Result<void> start(std::string_view key, const core::AssetId& actor);
    // Time left over after a timed scene goes to the next one.
    [[nodiscard]] core::Result<void> update(std::chrono::milliseconds elapsed);
    // Completes the scene's fade, text and movement. A scene without a duration
    // or dialogue then moves on at the next call. Fails when there is nothing
    // to complete and the scene ends by itself.
    [[nodiscard]] core::Result<void> advance();
    // Fails unless the sequence is skippable. Cancels its dialogue, starts
    // skip_event and completes. Later scenes' events do not run.
    [[nodiscard]] core::Result<void> skip();
    // Ends without publishing completion. Queued events still run.
    void cancel() noexcept;

    [[nodiscard]] bool active() const noexcept { return definition_ != nullptr; }
    [[nodiscard]] bool skippable() const noexcept;
    [[nodiscard]] bool blocks_input() const noexcept;
    // Null when nothing is playing. Valid until the sequence moves on.
    [[nodiscard]] const core::SequenceScene* scene() const noexcept;
    // Opacity of the scene's fade-in, from 0 to 1.
    [[nodiscard]] float fade() const noexcept;
    // In drawing order. Valid until the sequence moves on.
    [[nodiscard]] std::vector<SequenceElementView> elements() const;

private:
    [[nodiscard]] core::Result<void> enter(std::size_t index);
    [[nodiscard]] core::Result<void> next();
    void finish();
    void pass(std::uint64_t ms) noexcept; // Scene time and camera.
    void stop_dialogue() noexcept;
    // The conversation this scene opened is still running.
    [[nodiscard]] bool talking() const noexcept;
    [[nodiscard]] bool settled() const noexcept; // Nothing left to reveal.
    [[nodiscard]] core::Result<std::optional<ExecutionId>> run_event(
        const std::optional<core::AssetId>& event);

    const core::AssetRegistry& registry_;
    EventInterpreter& events_;
    DialogueRunner* dialogue_;
    Camera* camera_;
    std::shared_ptr<const core::SequenceDefinition> definition_;
    core::AssetId actor_{};
    std::size_t index_{};
    std::uint64_t time_ms_{}; // Time in the current scene.
    bool revealed_{};         // Completed early by advance.
    std::uint64_t conversation_{}; // Opened by this scene; zero for none.
    std::optional<core::Vec2f> camera_target_;
};

} // namespace retroforge::engine
