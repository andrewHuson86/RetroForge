#pragma once
#include <cstdint>
namespace retroforge::core {
enum class Axis : std::uint8_t { horizontal, vertical };
enum class Direction2D : std::uint8_t { up, down, left, right };
enum class AssetKind : std::uint8_t { unknown, texture, sprite, animation, map, entity_definition, item_definition, audio, tile, map_piece, currency_definition, equipment_definition, equipment_layout, character_definition, container_definition, reputation_definition, quest_definition, event_definition, trigger_definition, progression_definition, ability_definition, skill_tree_definition, effect_definition, spell_definition, recipe_definition, dialogue_definition, sequence_definition, instrument_definition, sound_effect_definition, music_definition };
} // namespace retroforge::core
