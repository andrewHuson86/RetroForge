#include <retroforge/engine/player_manager.hpp>

#include <cmath>
#include <string>

namespace retroforge::engine {
namespace {

using Done = core::Result<void>;

core::Error error(const char* code, const char* message)
{
    return {core::ErrorCategory::invalid_argument, code, message};
}

} // namespace

bool PlayerManager::ready() const noexcept
{
    const std::size_t needed = requirement_ == PlayerRequirement::two_characters ? 2 : 1;
    return !humans_.empty() && party_.size() >= needed;
}

PlayerManager::Member* PlayerManager::member(const core::AssetId& id) noexcept
{
    for (auto& entry : party_) {
        if (entry.character->instance_id() == id) {
            return &entry;
        }
    }
    return nullptr;
}

bool PlayerManager::taken(const Character* character) const noexcept
{
    for (const auto& [id, human] : humans_) {
        if (human.character == character) {
            return true;
        }
    }
    return false;
}

Character* PlayerManager::free_character() const noexcept
{
    for (const auto& entry : party_) {
        if (entry.character->available() && !taken(entry.character)) {
            return entry.character;
        }
    }
    return nullptr;
}

Done PlayerManager::add_character(Character& character)
{
    if (member(character.instance_id()) != nullptr) {
        return Done::failure(
            error("player.duplicate_character", "The character is already in the party."));
    }
    CompanionSetting companion;
    const auto& state = character.ai_state();
    if (state.mode == CharacterAiMode::stay) {
        companion.mode = CharacterAiMode::stay;
    } else if (state.mode == CharacterAiMode::follow) {
        companion.target = state.follow_target;
    }
    party_.push_back({&character, companion});
    for (auto& [id, human] : humans_) {
        if (human.character == nullptr && character.available()) {
            human.character = &character;
            break;
        }
    }
    return apply();
}

core::Result<PlayerId> PlayerManager::add_player(InputPlayerId input)
{
    using Added = core::Result<PlayerId>;
    if (humans_.size() >= max_human_players) {
        return Added::failure(error("player.limit", "No more human players can join."));
    }
    for (const auto& [id, human] : humans_) {
        if (human.input == input) {
            return Added::failure(
                error("player.duplicate_input", "The input player has already joined."));
        }
    }
    const PlayerId id = next_player_++;
    humans_.emplace(id, Human{input, free_character()});
    if (const auto applied = apply(); !applied) {
        return Added::failure(applied.error());
    }
    return Added::success(id);
}

Done PlayerManager::remove_player(PlayerId player)
{
    if (humans_.erase(player) == 0) {
        return Done::failure(error("player.not_found", "There is no such player."));
    }
    return apply();
}

Done PlayerManager::assign(PlayerId player, const core::AssetId& character)
{
    const auto human = humans_.find(player);
    Member* entry = member(character);
    if (human == humans_.end() || entry == nullptr) {
        return Done::failure(error("player.not_found", "There is no such player or character."));
    }
    if (human->second.character == entry->character) {
        return Done::success();
    }
    if (!entry->character->available() || taken(entry->character)) {
        return Done::failure(
            error("player.character_unavailable", "The character cannot be taken."));
    }
    human->second.character = entry->character;
    return apply();
}

Done PlayerManager::switch_character(PlayerId player)
{
    const auto human = humans_.find(player);
    if (human == humans_.end()) {
        return Done::failure(error("player.not_found", "There is no such player."));
    }
    std::size_t start = 0;
    for (std::size_t i = 0; i < party_.size(); ++i) {
        if (party_[i].character == human->second.character) {
            start = i + 1;
        }
    }
    for (std::size_t offset = 0; offset < party_.size(); ++offset) {
        Character* candidate = party_[(start + offset) % party_.size()].character;
        if (candidate->available() && !taken(candidate)) {
            human->second.character = candidate;
            return apply();
        }
    }
    return Done::failure(
        error("player.character_unavailable", "There is no character to switch to."));
}

Done PlayerManager::set_companion(const core::AssetId& character, CompanionSetting setting)
{
    Member* entry = member(character);
    if (entry == nullptr) {
        return Done::failure(error("player.not_found", "There is no such character."));
    }
    const bool follow = setting.mode == CharacterAiMode::follow;
    if ((!follow && setting.mode != CharacterAiMode::stay) ||
        (setting.target &&
         (!follow || *setting.target == character || member(*setting.target) == nullptr))) {
        return Done::failure(
            error("player.invalid_companion", "Follow another party character, or stay."));
    }
    entry->companion = std::move(setting);
    return apply();
}

PlayerState PlayerManager::state() const
{
    PlayerState result;
    for (const auto& [id, human] : humans_) {
        result.seats.push_back(human.character == nullptr
                                   ? std::nullopt
                                   : std::optional{human.character->instance_id()});
    }
    for (const auto& [character, companion] : party_) {
        result.companions.emplace(character->instance_id(), companion);
    }
    return result;
}

Done PlayerManager::restore(const PlayerState& state)
{
    const auto bad = [] {
        return Done::failure(error("player.invalid_state", "The saved players do not fit the party."));
    };
    const auto find = [this](const core::AssetId& id) -> Member* { return member(id); };
    std::vector<core::AssetId> seated;
    for (const auto& seat : state.seats) {
        if (!seat) continue;
        for (const auto& other : seated) {
            if (other == *seat) return bad();
        }
        if (find(*seat) == nullptr) return bad();
        seated.push_back(*seat);
    }
    for (const auto& [id, companion] : state.companions) {
        const bool follow = companion.mode == CharacterAiMode::follow;
        if (find(id) == nullptr || (!follow && companion.mode != CharacterAiMode::stay) ||
            (companion.target &&
             (!follow || *companion.target == id || find(*companion.target) == nullptr))) {
            return bad();
        }
    }
    for (const auto& [id, companion] : state.companions) {
        member(id)->companion = companion;
    }
    std::size_t seat = 0;
    for (auto& [id, human] : humans_) {
        human.character = nullptr;
        if (seat < state.seats.size() && state.seats[seat]) {
            human.character = member(*state.seats[seat])->character;
        }
        ++seat;
    }
    return apply();
}

std::vector<PlayerId> PlayerManager::players() const
{
    std::vector<PlayerId> result;
    for (const auto& [id, human] : humans_) {
        result.push_back(id);
    }
    return result;
}

std::optional<InputPlayerId> PlayerManager::input_player(PlayerId player) const noexcept
{
    const auto human = humans_.find(player);
    return human == humans_.end() ? std::nullopt : std::optional{human->second.input};
}

Character* PlayerManager::character_of(PlayerId player) const noexcept
{
    const auto human = humans_.find(player);
    return human == humans_.end() ? nullptr : human->second.character;
}

Done PlayerManager::apply()
{
    const Character* leader = nullptr;
    for (const auto& [id, human] : humans_) {
        if (human.character != nullptr) {
            leader = human.character;
            break;
        }
    }
    for (auto& [character, companion] : party_) {
        const bool human = taken(character);
        if (!human && character->control() == CharacterControl::scripted) {
            continue;
        }
        CharacterAiState state{CharacterAiMode::idle, character->ai_state().behavior, {}};
        if (!human) {
            state.mode = CharacterAiMode::stay;
            if (companion.mode == CharacterAiMode::follow) {
                if (companion.target) {
                    state.follow_target = *companion.target;
                } else if (leader != nullptr) {
                    state.follow_target = leader->instance_id();
                }
                if (!state.follow_target.is_null()) {
                    state.mode = CharacterAiMode::follow;
                }
            }
        }
        if (const auto set = character->set_ai_state(std::move(state)); !set) {
            return set;
        }
        character->set_control(human ? CharacterControl::human : CharacterControl::ai);
    }
    return Done::success();
}

MovementCommand CompanionController::command(const Character& character)
{
    const auto& state = character.ai_state();
    if (state.mode != CharacterAiMode::follow || !position_) {
        return {};
    }
    const auto from = position_(character.instance_id());
    const auto to = position_(state.follow_target);
    if (!from || !to) {
        return {};
    }
    const float x = to->x - from->x;
    const float y = to->y - from->y;
    const float distance = std::hypot(x, y);
    if (!(distance > stop_distance_) || !(distance > 0.0F)) {
        return {};
    }
    return {{x / distance, y / distance}};
}

} // namespace retroforge::engine
