#pragma once

#include <retroforge/core/tile_definition.hpp>
#include <retroforge/engine/character.hpp>
#include <retroforge/engine/event_interpreter.hpp>

#include <set>
#include <string_view>

namespace retroforge::engine {

// Matches notifications against trigger assets and runtime triggers, and starts
// their events. It is the interpreter's router: publish notifications to the
// interpreter, and matching happens in its update. Asset triggers fire in ID
// order, then runtime triggers in creation order. A one-shot trigger is spent
// when its event is queued. After notifications that end a quest or step, the
// runtime triggers it owns are removed.
//
// The registry and interpreter must outlive it. Not thread safe.
class TriggerSystem {
public:
    // Told about a trigger that could not be tested, or a refused notification
    // (null ID). It must not change the triggers.
    using ErrorListener = std::function<void(const core::AssetId&, const core::Error&)>;

    TriggerSystem(const core::AssetRegistry& registry, EventInterpreter& events);
    ~TriggerSystem() { events_.set_router({}); }
    TriggerSystem(const TriggerSystem&) = delete;
    TriggerSystem& operator=(const TriggerSystem&) = delete;

    void set_error_listener(ErrorListener listener) { errors_ = std::move(listener); }

    // Registers a runtime trigger and returns its ID.
    [[nodiscard]] core::Result<core::AssetId> add(core::TriggerData data,
                                                  core::RuntimeOwner owner);
    // Runtime triggers only; false if there is no such one.
    bool remove(const core::AssetId& id);
    // Removes an owner's runtime triggers; an empty step means all of them.
    void remove_owned(const core::AssetId& owner, std::string_view step = {});
    // Enabling a spent one-shot trigger does not make it fire again.
    [[nodiscard]] core::Result<void> set_enabled(const core::AssetId& id, bool enabled) {
        return events_.set_trigger_enabled(id, enabled);
    }
    [[nodiscard]] bool spent(const core::AssetId& id) const { return spent_.contains(id); }

    // Saved triggers' one-shot and enabled state, with the persistent runtime
    // definitions. Executions and waiting notifications are not included.
    [[nodiscard]] core::Result<std::string> serialize() const;
    // Replaces that state and the runtime definitions, cancelling all
    // executions. On failure nothing changes. Fails during update.
    [[nodiscard]] core::Result<void> load(std::string_view serialized);
    // Success if load would accept the text. Changes nothing.
    [[nodiscard]] core::Result<void> check(std::string_view serialized) const;

private:
    struct State {
        std::set<core::AssetId> spent;
        std::map<core::AssetId, bool> enabled;
        core::RuntimeDefinitions definitions;
    };
    [[nodiscard]] core::Result<State> parse(std::string_view serialized) const;
    [[nodiscard]] std::vector<EventRequest> route(const DomainNotification& notification);
    [[nodiscard]] bool saved(const core::AssetId& id) const;

    const core::AssetRegistry& registry_;
    EventInterpreter& events_;
    std::set<core::AssetId> spent_;
    ErrorListener errors_;
};

// A character using a tile, as an object_interacted notification: "key" is the
// tile's interaction action and "source_id" the tile definition. from and
// tile_centre are in logical pixels.
[[nodiscard]] core::Result<GameplayNotification> interact_with_tile(
    const core::TileDefinition& tile, const Character& character, core::Vec2f from,
    core::Vec2f tile_centre);

} // namespace retroforge::engine
