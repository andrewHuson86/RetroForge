#pragma once

#include <retroforge/engine/character.hpp>
#include <retroforge/engine/input_system.hpp>

#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace retroforge::engine {

using PlayerId = std::uint32_t;

enum class PlayerRequirement {
    single_player,  // One party character is enough; a second human is optional.
    two_characters  // Needs two party characters, played by one human or two.
};

inline constexpr std::size_t max_human_players = 2;

// What a character does while no human controls it. Without a target it follows
// the first human's character, and stays if there is none.
struct CompanionSetting {
    CharacterAiMode mode{CharacterAiMode::follow}; // follow or stay
    std::optional<core::AssetId> target;           // A party character's instance ID.
};

// Who plays what, for saving. Input devices are not part of it.
struct PlayerState {
    // The character of each joined human, in player ID order.
    std::vector<std::optional<core::AssetId>> seats;
    std::map<core::AssetId, CompanionSetting> companions; // By party character.
};

// Assigns human players to the party's characters. It sets only each character's
// control and AI mode, so inventory and other state are never reset or copied.
// Party characters are referenced, not owned, and must outlive this. An
// unassigned character under scripted control is left as it is. Not thread safe.
class PlayerManager {
public:
    explicit PlayerManager(PlayerRequirement requirement) : requirement_(requirement) {}

    // At least one human, and enough party characters.
    [[nodiscard]] bool ready() const noexcept;

    // Takes the initial companion setting from the character's AI state. A
    // waiting player gets the character.
    [[nodiscard]] core::Result<void> add_character(Character& character);

    // The player gets the first free available character, if there is one.
    [[nodiscard]] core::Result<PlayerId> add_player(InputPlayerId input);
    // The player's character goes to its companion setting.
    [[nodiscard]] core::Result<void> remove_player(PlayerId player);

    // Fails if the character is unavailable or another player has it.
    [[nodiscard]] core::Result<void> assign(PlayerId player, const core::AssetId& character);
    // Moves to the next free available character in party order.
    [[nodiscard]] core::Result<void> switch_character(PlayerId player);

    [[nodiscard]] core::Result<void> set_companion(const core::AssetId& character,
                                                   CompanionSetting setting);

    [[nodiscard]] PlayerState state() const;
    // Applies saved state to the joined humans in ID order; extra seats are
    // ignored and extra humans get no character. The party must already hold
    // every character named. On failure nothing changes.
    [[nodiscard]] core::Result<void> restore(const PlayerState& state);

    // The joined players, in ID order.
    [[nodiscard]] std::vector<PlayerId> players() const;
    [[nodiscard]] std::optional<InputPlayerId> input_player(PlayerId player) const noexcept;
    // Null for an unknown player or one without a character.
    [[nodiscard]] Character* character_of(PlayerId player) const noexcept;

private:
    struct Member {
        Character* character{};
        CompanionSetting companion;
    };
    struct Human {
        InputPlayerId input{};
        Character* character{};
    };

    [[nodiscard]] Member* member(const core::AssetId& id) noexcept;
    [[nodiscard]] bool taken(const Character* character) const noexcept;
    [[nodiscard]] Character* free_character() const noexcept;
    // Writes control and AI state to every party character.
    [[nodiscard]] core::Result<void> apply();

    PlayerRequirement requirement_;
    std::vector<Member> party_;
    std::map<PlayerId, Human> humans_;
    PlayerId next_player_{1};
};

// AI commands for following and staying. A follower heads for its target and
// stops within stop_distance. position returns nothing for a character that is
// not in the world.
class CompanionController final : public CharacterController {
public:
    using Position = std::function<std::optional<core::Vec2f>(const core::AssetId&)>;

    explicit CompanionController(Position position, float stop_distance = 24.0F)
        : position_(std::move(position)), stop_distance_(stop_distance) {}

    [[nodiscard]] CharacterControl source() const noexcept override { return CharacterControl::ai; }
    [[nodiscard]] MovementCommand command(const Character& character) override;

private:
    Position position_;
    float stop_distance_;
};

} // namespace retroforge::engine
