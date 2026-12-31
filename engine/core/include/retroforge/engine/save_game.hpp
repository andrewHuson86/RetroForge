#pragma once

#include <retroforge/engine/character.hpp>
#include <retroforge/engine/container.hpp>
#include <retroforge/engine/currency.hpp>
#include <retroforge/engine/effects.hpp>
#include <retroforge/engine/player_manager.hpp>
#include <retroforge/engine/progression.hpp>
#include <retroforge/engine/skills.hpp>
#include <retroforge/engine/spells.hpp>
#include <retroforge/engine/trigger_system.hpp>
#include <retroforge/engine/world.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace retroforge::engine {

// Runtime state only: definitions stay in the project's assets. See
// docs/DATA_FORMATS.md for the file.
inline constexpr std::uint32_t save_format_version = 1;

// The game's live stores. Saving reads them and loading replaces their contents.
// A save and the stores it is loaded into must have the same optional stores and
// the same wallet owners.
struct SaveStores {
    EventInterpreter& events;
    TriggerSystem& triggers;
    ReputationStore& reputation;
    QuestLog& quests;
    ProgressionStore* progression{};
    SkillStore* skills{};
    SpellStore* spells{};
    EffectStore* effects{};
    World* world{}; // Open with the same world definition.
    std::map<core::AssetId, Wallet*> wallets{}; // By owner.
};

struct SavedPosition {
    std::string instance;  // World section; the game's own name without a world.
    core::Vec2f position{}; // Logical pixels in the world.
};

// An actor (may be null) and a game variable's name.
using SaveVariableKey = std::pair<core::AssetId, std::string>;

// State the game holds itself.
struct SaveExtras {
    std::map<core::AssetId, SavedPosition> positions; // By saved character.
    std::map<SaveVariableKey, core::EventValue> variables;
    std::string settings; // A JSON object, as StandardMenus::serialize_settings; may be empty.
    PlayerState players;  // As PlayerManager::state.
};

struct SaveContents {
    std::vector<const Character*> characters;
    std::vector<const Container*> containers;
    SaveExtras extras;
};

// The game must use these in place of its old characters and containers,
// reattach listeners, and pass extras.players to a PlayerManager of the party.
struct LoadedGame {
    std::vector<std::unique_ptr<Character>> characters; // In saved order.
    std::vector<std::unique_ptr<Container>> containers;
    SaveExtras extras;
};

// Upgrades the payload of older saves, one version at a time.
class SaveMigrations {
public:
    // Takes the payload as JSON and returns it in the next version's form.
    using Step = std::function<core::Result<std::string>(std::string_view payload)>;

    // Registers the step from this version to from + 1. One step per version.
    [[nodiscard]] core::Result<void> add(std::uint32_t from, Step step);
    // Brings a payload of the given version up to save_format_version.
    [[nodiscard]] core::Result<std::string> migrate(std::uint32_t version,
                                                    std::string payload) const;

private:
    std::map<std::uint32_t, Step> steps_;
};

// The save document. Fails with save.busy unless events.idle().
[[nodiscard]] core::Result<std::string> write_save(const SaveStores& stores,
                                                   const SaveContents& contents);
// Loads a document into the stores. On failure the stores are unchanged.
[[nodiscard]] core::Result<LoadedGame> read_save(const core::AssetRegistry& registry,
                                                 const SaveStores& stores,
                                                 std::string_view document,
                                                 const SaveMigrations& migrations = {});

// write_save, then an atomic replacement of the file. The directory must exist.
// A failure leaves an earlier file as it was.
[[nodiscard]] core::Result<void> save_game(const std::filesystem::path& path,
                                           const SaveStores& stores,
                                           const SaveContents& contents);
[[nodiscard]] core::Result<LoadedGame> load_game(const std::filesystem::path& path,
                                                 const core::AssetRegistry& registry,
                                                 const SaveStores& stores,
                                                 const SaveMigrations& migrations = {});

} // namespace retroforge::engine
