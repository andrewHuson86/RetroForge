# RetroForge Data Formats

## Asset definition model (Phase 2.1)

Every project asset definition has the following common metadata:

| Field | Meaning |
|---|---|
| `id` | Persistent `AssetId`; never derived from display name or file order. |
| `kind` | Concrete `AssetKind` identifying the definition type. |
| `schema_version` | `VersionId` identifying the data schema version. |
| `display_name` | Human-readable non-empty name shown by tools. |
| `description` | Optional human-readable description. |
| `dependencies` | Zero or more references to other assets, each with a non-empty semantic role. |

Dependency references contain the target `AssetId` and a role describing why
the dependency exists (for example, `texture` or `animation`). The model
rejects null IDs, direct self-dependencies, and duplicate target IDs within one
definition. Missing-target and circular-dependency analysis belongs to the
asset reference resolution milestone.

Asset definitions describe reusable project data. Runtime instances and
mutable gameplay state are separate concepts and are not stored in
`AssetDefinition` or `AssetRegistry`.

## JSON asset definition format (Phase 2.2)

`JsonAssetDefinitionCodec` stores the common metadata envelope only. Typed
payloads are added by their own codecs; see Sprite definitions below.

Example:

```json
{
  "format": "retroforge.asset",
  "format_version": 1,
  "asset": {
    "id": "00000000-0000-4000-8000-000000000001",
    "kind": "sprite",
    "schema_version": {
      "major": 1,
      "minor": 0,
      "patch": 0
    },
    "display_name": "Hero",
    "description": "Player character sprite",
    "dependencies": [
      {
        "asset_id": "00000000-0000-4000-8000-000000000002",
        "role": "texture"
      }
    ]
  }
}
```

### Format rules

- `format` is the required marker `retroforge.asset`.
- `format_version` is the required unsigned 32-bit envelope version. This
  implementation supports version 1 and rejects other versions explicitly.
- `asset.id` is a canonical UUID string accepted by `AssetId::parse`.
- `asset.kind` names a concrete `AssetKind`; `docs/ai/capabilities.json` lists
  them all.
- `schema_version` contains non-negative 32-bit `major`, `minor`, and
  `patch` integers. The metadata validator additionally requires major >= 1.
- `display_name` is required and must pass common metadata validation.
- `description` is optional when reading and defaults to an empty string;
  writers always emit it.
- `dependencies` is a required array. Each entry requires canonical
  `asset_id` and non-empty `role` strings.
- Unknown object members are ignored to permit additive forward-compatible
  fields. Required members and their types are still validated.
- The codec rejects malformed JSON, invalid metadata, mismatched asset kinds,
  and unsupported envelope versions through structured serialization errors.
- The codec preserves the asset schema version but does not migrate between
  schema versions. Migration policy belongs to a later compatibility milestone.

The implementation uses nlohmann/json 3.12.0. CMake fetches this pinned version
by default; set `RETROFORGE_FETCH_NLOHMANN_JSON=OFF` to use an installed
nlohmann_json package (version 3.11 or newer).


## Dependency graph resolution (Phase 2.3)

The dependency resolver analyzes all registered asset definitions. It does not
change the serialized metadata format: dependency edges remain the
`asset_id` and `role` pairs shown above.

For a valid graph, the resolver returns a deterministic dependency-first
sequence suitable as an input to a later asset-loading stage. Missing targets
are reported with the source asset ID, target asset ID, and role. Directed
cycles are reported as closed paths with the first ID repeated at the end.
When any missing target or cycle is found, the sequence is empty; callers must
correct the graph before attempting an ordered load.

## Validation diagnostics (Phase 3.1)

Validation diagnostics are runtime output, not a new serialized asset format.
Each message contains a severity (`info`, `warning`, or `error`), a
caller-defined stable code, and a human-readable message. Optional context
identifies an asset ID, object type, field path, and source file path.

A validation result is an ordered collection of messages. Multiple validators
can contribute diagnostics to the same result. Informational messages and
warnings do not block compilation; one or more errors do. Formatted output
presents one diagnostic per line while retaining the result's insertion order.


## Built-in validation rules (Phase 3.2)

The built-in validators do not change the serialized asset format. They inspect
the common metadata and dependency references already defined above:

- Object-level metadata validation checks required values and each dependency
  entry, reporting separate diagnostics for independent failures.
- Project-level dependency validation checks that every referenced target is
  registered and that the directed dependency graph contains no cycles.
- Diagnostics are validation output only; they are not written into asset JSON.


## Validation profiles (Phase 3.3)

Validation profiles are execution policy, not serialized asset data. A profile
maps exact diagnostic codes to settings:

- `enabled`: whether diagnostics with that code are retained.
- `severity_override`: optional replacement severity; when absent, the
  validator-assigned severity is preserved.

Codes not present in a profile remain enabled and unchanged. The built-in
editor profile downgrades missing-dependency and dependency-cycle diagnostics
to warnings; runtime and build profiles retain their original severities.
Profiles are configured in code and are not written into asset JSON.

## Texture definitions (Phase 20.1)

`JsonTextureDefinitionCodec` reads an optional `texture` object inside `asset`.
Without it the texture has no image yet.

```json
"texture": {"file": "textures/tileset.png"}
```

- `file` is required in the object. It is a `.png` path (any letter case) from
  the project root, not from the asset's folder, with `/` separators. It cannot
  contain `\`, `:`, control characters, or empty, `.` or `..` parts.
- Asset operations report `asset.texture.file_missing` (a warning in the editor
  profile, otherwise an error), `asset.texture.file_not_png` and
  `asset.texture.file_outside_project`. Only the PNG signature is read.

## Sprite definitions (Phase 5.2)

`JsonSpriteDefinitionCodec` adds a required `sprite` object inside `asset`. The
asset has `kind` `sprite` and exactly one dependency with role `texture`.

```json
"sprite": {
  "source": {"x": 16, "y": 0, "width": 16, "height": 16},
  "display_size": {"x": 32, "y": 32},
  "origin": {"x": 16, "y": 31},
  "offset": {"x": 0, "y": 0},
  "flip_horizontal": false,
  "flip_vertical": false
}
```

All fields are required 32-bit integers or booleans. `source` is all zero (whole
image) or has a non-negative position and positive size. `display_size` is zero
(source size) or positive. Bounds against the image are checked when drawing.

## Animation definitions (Phase 6.1)

`JsonAnimationDefinitionCodec` adds a required `animation` object inside `asset`.
The asset has `kind` `animation` and lists each sprite it uses once as a
dependency with role `sprite`.

```json
"animation": {
  "loop": true,
  "direction": "forward",
  "completion": "hold_last_frame",
  "frames": [
    {"sprite_id": "00000000-0000-4000-8000-000000000002",
     "duration_ms": 100, "events": ["step"]}
  ]
}
```

`direction` is `forward`, `reverse` or `ping_pong`. `completion` is
`hold_last_frame`, `return_to_first_frame` or `hide`; it applies only when
`loop` is false, and "first" and "last" are in playback order. At least one frame
is required. `duration_ms` is an unsigned 32-bit integer above zero. `events` is
optional when reading; names are non-blank and unique within a frame.

## Tile definitions (Phase 9.1)

`JsonTileDefinitionCodec` adds a required `tile` object inside `asset`. The asset
has `kind` `tile` and its `id` is the tile ID. A visible tile has exactly one
dependency with role `sprite`; a hidden one has at most one.

```json
"tile": {
  "size": {"x": 16, "y": 16},
  "visual": {"visible": true,
             "tint": {"red": 255, "green": 255, "blue": 255, "alpha": 255}},
  "collision": {"shape": "trigger",
                "bounds": {"x": 4, "y": 0, "width": 8, "height": 16},
                "layer": 1, "mask": 4294967295},
  "terrain": "ladder",
  "movement": {"speed_scale": 1.0, "blocked_capabilities": [], "area": "climbing"},
  "layer": "decoration",
  "interaction": {"action": "read", "range": 8.0}
}
```

All fields except `interaction` are required.

- `size` is positive.
- `shape` is `none`, `solid` or `trigger`. `bounds` is all zero (whole tile) or a
  positive rectangle inside the tile; with `none` it must be all zero. `layer`
  and `mask` are non-zero unless the shape is `none`.
- `terrain` is a free name, or empty.
- `speed_scale` is finite and non-negative. `blocked_capabilities` uses `walk`,
  `jump`, `swim`, `climb` and `run`.
- `area` is `none`, `swimming` or `climbing`; the last two need `trigger`.
- `layer` is `background`, `ground`, `decoration` or `foreground`.
- `interaction.action` is not blank; `range` is finite and non-negative.

Sample assets are in `samples/tiles/`. Their texture asset names no image; none is
included.

## Map definitions (Phase 9.2)

`JsonMapDefinitionCodec` adds a required `map` object inside `asset`. The asset
has `kind` `map`.

```json
"map": {
  "size": {"x": 2, "y": 1},
  "tile_size": {"x": 16, "y": 16},
  "layers": [{"name": "floor", "depth": "ground", "visible": true,
              "collision": true, "cells": [1, 0]}],
  "objects": [{"name": "chest", "asset_id": "<uuid>", "position": {"x": 8, "y": 8}}],
  "properties": {"music": "cave"}
}
```

All fields are required.

- `size` is in cells, at most 1048576 cells. `tile_size` is 1 to 1024 per side.
- At most 32 layers, with unique names. `depth` uses the tile layer names.
- `cells` is row by row. 0 is empty; n is the nth dependency with role `tile`.
  Every such tile must have the map's tile size.
- Objects are placement references only. Names are unique, `asset_id` is also a
  dependency with role `object`, and `position` (pixels) is inside the map.
- `properties` maps names to strings.

The sample is `samples/maps/meadow.map.json`; it uses the tiles in `samples/tiles/`.


## Map piece definitions (Phase 10.1)

A map piece is a reusable immutable `map_piece` asset definition. Its map data
reuses tile layers, object placements, dimensions and tile size. Additional
fields contain named entry and exit points, named connections (each references
one local exit and one local entry), environmental string settings, and bounded
trigger placements with action names. Entry/exit names and connection names
are unique; point and trigger bounds must be inside the piece. The asset kind
must be `map_piece` and positions and sizes must be 32-bit integers. Runtime instances
hold a shared reference to the definition and their own placement/state; mutable
instance data is not serialized into the definition. The JSON payload is stored
under `asset.map_piece` alongside the reusable `asset.map` data. A sample is
in `samples/map_pieces/stone_room.map_piece.json`.

## Item definitions (Phase 11.1)

`JsonItemDefinitionCodec` adds a required `item` object inside `asset`. The asset
has `kind` `item_definition` and its `id` is the item ID. It has at most one
dependency with role `icon` and one with role `sprite`, both sprite assets. They
must be different assets, because a dependency cannot be listed twice. The
name and description are the common metadata.

```json
"item": {
  "category": "consumables", "value": 25, "weight": 3,
  "stack_limit": 10, "max_quantity": 30, "max_durability": 0,
  "usable": true, "consumable": true, "equipment": "", "quest_item": false,
  "properties": {"heal": 20, "scale": 1.5, "effect": "heal", "cursed": false}
}
```

All fields are required.

- `category` is not blank. `equipment` is a free classification, or empty.
- `value`, `weight` and the limits are unsigned 32-bit integers.
- `stack_limit` is at least 1 and no larger than a non-zero `max_quantity`.
  `max_quantity` 0 is unlimited.
- `max_durability` 0 means no durability; otherwise `stack_limit` is 1.
- `properties` maps non-blank names to booleans, signed 64-bit integers, finite
  numbers or strings.

Item instances are saved only as part of an inventory.

## Inventories (Phase 11.2)

`Inventory::serialize` and `load` use this document:

```json
{
  "format_version": 1,
  "inventory": {
    "limits": {"max_stacks": 20, "max_weight": 100,
               "categories": [], "item_limits": {}},
    "items": [{"instance_id": "<uuid>", "definition_id": "<uuid>",
               "quantity": 1, "durability": 40}]
  }
}
```

- `max_stacks`, `max_quantity` and `max_weight` are unsigned; an absent one is
  unlimited. `categories` (empty allows all) and `item_limits` (definition ID to
  unsigned maximum) are required.
- `durability` is present only for items that have it.
- Loading replaces the inventory and fails, changing nothing, if the document or
  an item is invalid, a definition is unknown or the limits are exceeded.

## Currency definitions (Phase 11.3)

`JsonCurrencyDefinitionCodec` adds this to the common asset document, with kind
`currency_definition`:

```json
"currency": {"max_balance": 0,
             "denominations": [{"id": "<name>", "value": 1}]}
```

`max_balance` 0 is unlimited. Names and positive values are unique and one value
is 1. A dependency with role `denomination.<name>` names that denomination's item.

## Wallets (Phase 11.3)

```json
{"format_version": 1,
 "wallet": {"limits": {"<currency uuid>": 500},
            "balances": {"<currency uuid>": 120}}}
```

Balances are positive base units. Loading replaces the wallet and fails,
changing nothing, if a currency is unknown or a limit is exceeded.

## Equipment (Phase 12.1)

Both use the common asset document with one added object.

Kind `equipment_layout` lists the slots and categories a game allows. Both lists
are non-empty, with unique, non-blank names.

```json
"equipment_layout": {"slots": ["main_hand", "head"], "categories": ["weapon", "armor"]}
```

Kind `equipment_definition` makes one item equippable:

```json
"equipment": {
  "slots": ["main_hand"], "requirements": {"strength": 5},
  "modifiers": {"agility": -1}, "attack": {"slash": 12}, "protection": {},
  "effects": [{"trigger": "equip", "effect": "play_sound",
               "parameters": {"sound": "unsheathe"}}]
}
```

- Dependencies: one `item` (item definition), one `layout`, and at most one
  `appearance` (sprite or animation).
- All fields are required. `slots` lists the slots it can go in, any one of them.
- Statistics are signed 64-bit integers; requirement minimums are at least 0.
- `trigger` is `equip`, `unequip` or `equipped`. `parameters` follows the item
  `properties` rules.
- Category, weight and durability are the item's `equipment`, `weight` and
  `max_durability`. The icon and world sprite also stay on the item.

Samples are in `samples/equipment/`.

## Characters (Phase 12.3)

Kind `character_definition` needs one `layout` dependency, and may have one
`sprite` and any number of `animation.<name>` dependencies. Its `character`
object is shown in `samples/characters/hero.character.json`. `max_stacks` and
`max_weight` are inventory limits, with 0 for unlimited. Movement capabilities
are `walk`, `jump`, `swim`, `climb` and `run`.

Saved characters and equipment are versioned JSON documents
(`"format_version": 1`) written by `Character::serialize` and
`Equipment::serialize`.

## Container definitions (Phase 13.2)

The common asset document with kind `container_definition` and a `container`
object. All fields are required.

```json
"container": {"contents": {"coins": 8}, "max_stacks": 0, "max_weight": 0,
              "locked": true, "consume_key": false, "auto_collect": false}
```

Dependency roles: `content.<name>` (an item, one per `contents` entry, with a
positive quantity), `key` (an item; required if `locked` or `consume_key`),
`sprite` and `animation.open`. `0` means no capacity limit. One asset can fill
only one role, so a container cannot hold its own key as starting content.

A saved `engine::Container` is `{"format_version": 1, "container": {...}}` with
`instance_id`, `definition_id`, `locked`, `opened` and `inventory` (an inventory
document).


## Reputation definitions and runtime state (Phase 14.1)

A `reputation_definition` asset is the common document with a `reputation`
object. All numbers are signed 64-bit integers and all fields are required.

```json
"reputation": {
  "target_type": "faction",
  "minimum": -100, "maximum": 100, "default": 0,
  "levels": [
    {"id": "unfriendly", "name": "Unfriendly", "minimum": -100, "maximum": -1},
    {"id": "neutral", "name": "Neutral", "minimum": 0, "maximum": 49},
    {"id": "friendly", "name": "Friendly", "minimum": 50, "maximum": 100}
  ]
}
```

`target_type` is `faction`, `organization` or `individual`. Levels have unique
non-blank IDs and names and cover the bounds in ascending order with no gaps or
overlaps. Each level minimum after the first is a threshold.

Saved values are versioned separately; levels are not stored:

```json
{"format_version": 1, "reputation": {"values": [
  {"actor_id": "<uuid>", "target_id": "<uuid>", "value": 10}
]}}
```

Loading rejects unknown targets, out-of-bounds values and duplicate pairs.

## Quest definitions and runtime instances (Phase 14.2)

A `quest_definition` asset is the common asset document with a `quest` object:

```json
{"name": "", "description": "", "category": "main", "repeatable": false,
 "requirements": [{"type": "statistic", "key": "strength", "minimum": 5}],
 "steps": [{"id": "talk", "description": "", "sequential": true,
   "objectives": [{"id": "greet", "description": "", "type": "dialogue",
                   "key": "hello", "count": 1}],
   "branches": [], "final": false}],
 "rewards": [{"id": "coins", "type": "currency", "target": "<uuid>", "amount": 7}]}
```

- Requirement types: `quest_status`, `item`, `statistic`, `reputation`, `world`.
- Objective types: `item_collection`, `entity_defeat`, `interaction`,
  `dialogue`, `location`, `container`, `quest_state`, `reputation`.
- Requirements and objectives may have `target`, `key`, `minimum`, `maximum`,
  `level` and `status` (default `completed`).
- Step IDs are unique in the quest, as are objective IDs across all steps. Every
  step has at least one objective.
- A branch is `{"step", "requirements", "choice"}` and must lead to a later
  step. A step without branches leads to the next in order; `final` ends the
  quest.
- `name` and `description` in `quest` are for runtime-created quests; assets use
  their metadata.

Saved instances are a separate versioned document:

```json
{"format_version": 1, "quests": {"instances": [{
  "instance_id": "<uuid>", "definition_id": "<uuid-or-null>",
  "owner_id": "<uuid>", "status": "active", "current_step": "talk",
  "completed_steps": [], "progress": {"greet": 1}, "claimed_rewards": [],
  "deliveries": [], "content": {}
}]}}
```

`content` has the `quest` form: the whole quest when `definition_id` is null,
otherwise only added steps and objectives (an added step with an existing ID
contributes objectives to it). Loading is all or nothing. It rejects unknown
references and state that no longer fits the definition. There is no migration
from other versions.

## Character progression definitions and runtime state (Phase 14.7)

A `progression_definition` asset adds a `progression` object to the common
asset document:

```json
{
  "thresholds": [100, 250, 500],
  "overflow": "discard",
  "awards": {"defeat.wolf": 40},
  "rewards": [{"id": "points2", "level": 2, "type": "skill_points", "amount": 1}]
}
```

- `thresholds` are the total experience for levels 2 onward, positive and
  strictly ascending. The maximum level is their count plus one.
- `overflow` is `discard` (stop at the last threshold) or `keep`.
- A reward may also have `target` (asset ID) and `key`. IDs are unique.
  `skill_points`, `item`, `currency`, `statistic` and `reputation` are checked;
  other types are left to their handler.

`ProgressionStore` saves its own document, keyed by character instance ID. It is
not part of the character document; save them together.

```json
{
  "format_version": 1,
  "progression": {"characters": [{
    "character_id": "...", "definition_id": "...", "experience": 425,
    "skill_points": 3, "claimed_rewards": ["points2"], "deliveries": []
  }]}
}
```

The level is derived from experience, never stored. Changing thresholds can
therefore change a saved character's level. Claimed rewards are not granted
again; rewards that become due are granted by `claim_rewards`. Saves without
progression need no migration: add each character to the store.

## Skill trees and learned abilities (Phase 14.8)

Implemented in 14.8a: an `ability_definition` asset adds
`"ability": {"activation": "passive" | "activated"}`. A `skill_tree_definition`
adds `skill_tree` with `branches` (names) and `nodes`: `id`, `branch`,
`max_rank`, `cost` (skill points per rank), `level`, `prerequisites`
(`node`, `rank`), `conditions` (game-defined names) and optional `ability`.
`SkillStore` saves `{"format_version": 1, "skills": {"characters": [...]}}`;
each character has `character_id`, `trees` (`tree_id`, `ranks`) and `abilities`
(IDs granted directly). Loading rejects unknown nodes and ranks above the
maximum. The later paragraphs on skill trees describe the planned design.

Added in 14.8d, all optional per node: `requirements` (the quest requirement
form), `item_costs` (`item_id`, `quantity`) and `currency_costs`
(`currency_id`, `amount` in base units). Costs are paid for each rank.

### Effects (implemented in 14.8b)

An `effect_definition` asset adds:

```json
"effect": {
  "timing": "periodic", "polarity": "harmful", "stacking": "stack",
  "duration_ms": 3000, "interval_ms": 1000, "max_stacks": 2,
  "dispellable": true, "group": "", "modifiers": {"strength": -1},
  "actions": [{"phase": "tick", "type": "health", "name": "", "amount": -5}]
}
```

- `timing` is `immediate`, `timed` or `periodic`; `polarity` is `beneficial` or
  `harmful`; `stacking` is `stack`, `refresh`, `replace` or `reject`; `phase` is
  `apply`, `tick`, `expire` or `remove`.
- `duration_ms` 0 lasts until removed. Intervals are at least 100 ms. Only
  `stack` allows `max_stacks` above 1.

`EffectStore` saves `{"format_version": 1, "effects": {"next_sequence": n,
"active": [...]}}`. Each entry has `target_id`, `effect_id`, `source_id`,
`stacks`, `remaining_ms`, `next_tick_ms` and `sequence`. Loading runs no actions.

### Spells (implemented in 14.8c)

A `spell_definition` asset adds:

```json
"spell": {
  "ability_id": "<id>", "target": "character", "range": 50,
  "cooldown_ms": 1000, "health_cost": 2,
  "item_costs": [{"item_id": "<id>", "quantity": 2}],
  "conditions": [], "effect_ids": ["<id>"], "interaction": ""
}
```

- `target` is `self`, `character` or `object`. Object spells name an
  `interaction` and no effects; the others list effects and no interaction.
- `ability_id` is an activated ability. Having it is permanent access.
- `range` 0 is unlimited. Self spells have none.

`SpellStore` saves `{"format_version": 1, "spells": {"grants": [...],
"cooldowns": [...]}}`. Grants have `caster_id`, `spell_id`, `source_id`,
`remaining_ms` (0 until revoked) and `charges` (0 unlimited); cooldowns have
`caster_id`, `spell_id` and `remaining_ms`. Permanent access is saved with the
skills, not here.

### Shared use and item use (implemented in 14.8d)

A spell may also have `currency_costs` (`currency_id`, `amount`). A usable item
may add:

```json
"use": {
  "target": "self", "range": 0, "conditions": [], "effect_ids": ["<id>"],
  "spells": [{"spell_id": "<id>", "duration_ms": 0, "charges": 2}],
  "interaction": ""
}
```

All fields are required. `self` and `character` uses need effects or spells;
`object` uses need an interaction only. `consumable` takes one unit per use.

Level and quest rewards of type `spell_timed` or `spell_charges` take the spell
as `target` and milliseconds or casts as `amount`. The `spell.grant` action takes
`spell` and optional `duration_ms`, `charges` and `source`.

Skill-tree definitions are immutable project data. They contain a stable tree
ID, named branches/nodes, node prerequisites, unlock costs, rank limits and
unlock results. Node IDs are stable and unique within their tree. Prerequisites
may refer to character level, statistics, other nodes, quests, items or typed
game conditions. Validation must reject missing references, impossible costs
and prerequisite cycles. A node may unlock a passive modifier, an active
ability or a spell; the exact result types must be typed and validated.

Character runtime/save data records unlocked node IDs and ranks, plus the IDs
of permanently learned abilities/spells. This state is separate from the tree
definition and from active temporary effects. A conceptual runtime shape is:

```json
{
  "format_version": 1,
  "skills": {
    "unlocked_nodes": [{"tree_id": "<uuid>", "node_id": "<node-id>", "rank": 1}],
    "learned_abilities": ["<ability-uuid>"]
  }
}
```

## Abilities, spells and effect definitions (Phase 14.8)

Ability and spell definitions are reusable assets with stable IDs and typed
references. A spell definition describes acquisition/use requirements,
targeting rules, costs, action/result definitions and the effect definitions
it may apply. A spell can be granted permanently through a quest reward or
skill node, or temporarily by an item, event or other configured source. The
runtime representation must distinguish permanent learned access from
temporary grants and must define how temporary grants expire or are revoked.

Effect definitions describe reusable beneficial or harmful effects. They may
specify immediate application, periodic changes, duration, interval, stacking
and refresh policy, dispel/removal rules, and actions on application, tick or
expiration. Timed and periodic effects require deterministic scheduling and
explicit save/load semantics, including the next scheduled tick or a defined
recalculation rule. Runtime active-effect records identify the effect
 definition, source and target, remaining duration/stack state, and any
per-instance tick data. They are save data, not edits to the definition.

Spells, usable items, weapon-like actions and object interactions should use a
common typed result/effect vocabulary where practical. Results may reference
stat changes, damage/healing, effect application/removal, inventory or world
changes, resource costs and event/notification categories. Definitions contain
parameters and stable asset references, never executable C++ or arbitrary
scripts. The exact asset kinds, payload schemas, codecs and migration rules are
to be finalized by Phase 14.8; these descriptions are requirements, not a
claim that those codecs already exist.

## Crafting recipe definitions (Phase 14.9)

A `recipe_definition` asset is the common document with a `recipe` object:

```json
"recipe": {
  "description": "An axe",
  "inputs": [{"item_id": "<uuid>", "quantity": 2}],
  "outputs": [{"item_id": "<uuid>", "quantity": 1}],
  "tools": [{"item_id": "<uuid>", "mode": "damaged", "durability_loss": 4}],
  "item_costs": [{"item_id": "<uuid>", "quantity": 1}],
  "currency_costs": [{"currency_id": "<uuid>", "amount": 5}],
  "ability_ids": ["<uuid>"],
  "requirements": [{"type": "world", "key": "forge_lit"}],
  "conditions": ["at_forge"]
}
```

`mode` is `retained`, `consumed` or `damaged`; only `damaged` has a positive
`durability_loss`, and its item needs durability. Inputs total at least two
units and there is at least one output. An item is at most one of an input, a
tool or an item cost; an output may repeat any of them. Repeated IDs are
rejected. `requirements` use the quest requirement form.

## Event and trigger definitions (Phase 14.3–14.5)

`event_definition` and `trigger_definition` assets are the common document with
an `event` or `trigger` object:

```json
"event": {
  "reentry": "queue",
  "variables": {"count": {"type": "integer", "value": 1}},
  "condition": {"type": "not", "children": [{"type": "world", "key": "night"}]},
  "actions": [{"id": "say", "type": "message.show",
               "parameters": {"text": {"type": "text", "value": "Hello"}}}]
}
```

```json
"trigger": {
  "category": "object_interacted", "policy": "once", "persistence": "saved",
  "enabled": true, "match": {"key": {"type": "text", "value": "lever"}},
  "event": {"scope": "asset", "id": "<uuid>"}
}
```

- A value has a `type` and one of `value`, `variable` (declared by the event),
  `game` (game variable) or `payload` (notification field). Types: `boolean`,
  `integer`, `number`, `text`, `id`; literal-only nested objects `quest`,
  `quest_step`, `quest_objective`, `event`, `trigger`.
- Condition types: `all`, `any`, `not`, `reputation`, `quest_state`,
  `step_state`, `objective_state`, `inventory`, `statistic`, `compare`, `world`.
  Limits: depth 32, 256 nodes per event or trigger.
- An action may have `condition`, `delay_ms` and `store` (variable receiving
  its result). An event has 1 to 256 actions.
- Triggers may filter by `actor`, `source` and `match`.
- `trigger.create` takes an optional `event` ID. It replaces the nested
  trigger's target with that runtime event; write any non-null placeholder UUID
  with scope `runtime` in the document.
- `quest.report` takes `type` (text), and optionally `target` (id), `key`
  (text), `count` (integer) and `delivery` (id).
- Audio actions (optional parameters marked `?`):
  - `audio.play_sound`: `sound` (id of a `sound_effect_definition`), `volume?`,
    `pan?`.
  - `audio.play_music`: `music` (id of a `music_definition`), `sync?`
    (`immediate`, `bar`, `loop_end`), `fade_ms?` (crossfade), `restart?`.
  - `audio.stop_music`: `fade_ms?`. `audio.pause_music`, `audio.resume_music`:
    none.
  - `audio.fade_music`: `volume`, `duration_ms`. `audio.set_tempo`: `bpm`.
    `audio.set_loop`: `start`, `end` (ticks; both 0 removes the loop).
  - `audio.set_bus_volume` (`bus`, `volume`), `audio.set_bus_pan` (`bus`,
    `pan`), `audio.set_bus_muted` (`bus`, `muted`). Bus: `music`, `effects`,
    `ambience`, `ui`.
  - `audio.set_effects`: `bus` and any `BusEffects` field name. It replaces all
    effects of the bus; omitted ones take their default.
  - `volume`, `pan`, `bpm` and fractional effect values have type `number`;
    `bits`, `downsample`, times and ticks have type `integer`.
  - Before Phase 18.6, `sound` and `music` required the `audio` asset kind.
- Unknown members are rejected.

Standalone forms are `{"format_version": 1, "event": {...}}`, the same with
`trigger`, and for runtime content:

```json
{"format_version": 1, "definitions": {
  "events": [{"id": "<uuid>", "owner": {"id": "<uuid>", "step": "talk"},
              "persistent": true, "event": {}}],
  "triggers": [{"id": "<uuid>", "owner": {"id": "<uuid>", "step": ""},
                "trigger": {}}]}}
```

Event definitions contain stable IDs, ordered typed action definitions,
composable conditions (AND, OR, NOT), optional variables and execution policy.
Action parameters are typed data; project data never contains executable C++.
Conditions can query reputation values/levels, quest and step/objective state,
inventory, statistics, variables and world state.

Trigger definitions identify notification categories, optional actor/source
filters, conditions, one-shot/repeatable policy, target event references and
persistence policy. Runtime-created event and trigger definitions are owned by
their creator (for example, a runtime quest instance or step) and have explicit
serialization rules. Trigger notifications include quest availability,
activation, step/objective completion and quest terminal states, plus
reputation value/level/threshold transitions.

Save data stores
runtime trigger enablement/one-shot state and runtime-created definitions that
must survive reload. Delayed event execution state must either be serialized
with deterministic continuation semantics or be resolved by an explicit
save-boundary policy; it must never be silently lost. The policy is that
executions and waiting notifications are not saved, and a game saves when
`EventInterpreter::idle()` is true.

## Trigger state (Phase 14.5)

`TriggerSystem::serialize` writes `format_version` 1, `spent` (trigger IDs),
`enabled` (trigger ID to boolean, for trigger assets) and `definitions` (a
runtime definitions document).

## Dialogue definitions (Phase 17.1)

`dialogue_definition` assets are the common document with a `dialogue` object:

```json
"dialogue": {
  "key": "smith_greeting",
  "characters_per_second": 30,
  "speakers": {"smith": {"name": "Smith", "portrait": "<uuid>"}},
  "start": "hello",
  "nodes": [
    {"id": "hello", "speaker": "smith", "text": "Need a sword?",
     "choices": [{"id": "yes", "text": "Yes", "next": "deal", "event": "<uuid>"},
                 {"id": "friend", "text": "As a friend?", "next": "deal",
                  "condition": {"type": "world", "key": "trusted"}}]},
    {"id": "deal", "text": "Done.",
     "branches": [{"condition": {"type": "world", "key": "night"}, "next": ""}],
     "next": ""}
  ]
}
```

- `key` is what `dialogue.start` and `dialogue_completed` name. It is unique in
  a project.
- `characters_per_second` 0 (the default) shows text at once.
- A portrait is a texture or sprite ID; a node's replaces the speaker's. A node
  without `speaker` is narration.
- A node's `event` starts when it is entered, a choice's when it is chosen.
- Conditions are those of events, including `compare` on `game` variables, but
  `variable` and `payload` operands are rejected.
- Without a visible choice, the first true branch is followed, otherwise
  `next`. An empty or absent `next` ends the dialogue.
- 1 to 512 nodes; at most 16 choices and 16 branches each. Unknown members are
  rejected.
- A conversation in progress is not saved.

For an NPC, either call `DialogueRunner::start` from the interaction listener,
or trigger an event with a `dialogue.start` action. That action does not wait;
continue with a `dialogue_completed` trigger matching `key`.

## Sequence definitions (Phase 17.2)

Title screens, cutscenes, intros, endings and credits are `sequence_definition`
assets: the common document with a `sequence` object.

```json
"sequence": {
  "key": "intro",
  "skippable": true,
  "block_input": true,
  "skip_event": "<uuid>",
  "scenes": [
    {"id": "castle", "duration_ms": 4000, "transition_ms": 500, "audio": "<uuid>",
     "camera": {"center": {"x": 640, "y": 360}, "transition_ms": 2000},
     "elements": [
       {"type": "background", "asset": "<uuid>"},
       {"type": "animation", "asset": "<uuid>", "position": {"x": 20, "y": 90},
        "move_to": {"x": 140, "y": 90}, "move_ms": 3000},
       {"type": "text", "text": "Long ago...", "characters_per_second": 20,
        "position": {"x": 40, "y": 150}, "start_ms": 500}
     ]},
    {"id": "king", "dialogue": "king_speech", "event": "<uuid>"}
  ]
}
```

- `key` is what `sequence.start` and `sequence_completed` name. It is unique in
  a project.
- `skippable` defaults to false, `block_input` to true.
- Scenes play in order. `duration_ms` 0 waits for `advance`, or for the
  dialogue to end. A timed scene with a dialogue waits for both. A scene waits
  for, and cancels, only the conversation it opened.
- Elements are listed back to front. `background` and `sprite` take a texture or
  sprite, `animation` an animation, `text` only text. `move_to` and `move_ms`
  go together. Positions are canvas pixels; camera centres are world pixels.
- `audio` is an audio asset, not yet played (Phase 18). Animation frame events
  are not raised.
- Skipping starts `skip_event`, not the events of later scenes: put state the
  story needs there. A skipped sequence still publishes `sequence_completed`.
- 1 to 256 scenes; at most 64 elements each. Unknown members are rejected.

A title screen is a sequence with one waiting scene. To loop or branch, start
another sequence from a `sequence_completed` trigger.

## UI screen layouts (Phase 16.1)

`parse_ui_screens` reads `{"screens": [...]}`; see
`runtime/game_launcher/assets/demo_ui.json`. These are not yet project assets.

A screen has `name`, `elements` and optional `transition_ms` (0 to 10000).
An element has `type` (`panel`, `text`, `image`, `button` or `list`) and:

- `id`: required for buttons and lists, unique in the screen.
- `anchor`: `[x, y]`, each `start`, `center` or `end`. `offset` and `size` are
  `[x, y]` in unscaled pixels. Only text may have a zero size.
- `color`: `[r, g, b, a]`, for panels and text (button and list labels too).
- `text`, `image` (a name the game resolves, for a texture or sprite), `items`.
- `target` (screen to open), `back`, `enabled`: see `UiElement`.

A screen may also set `wrap` (default true: focus wraps at both ends), `cancel`
(default true: the cancel action leaves the screen) and `sounds`, an object of
`move`, `select` and `back` names returned by `Ui::take_sound`.

## Standard menus (Phase 16.3)

`StandardMenus` acts on these screens and element IDs. All are optional.
Backgrounds, text, icons and animation are ordinary elements; an animated image
is one whose lookup returns the current frame.

| Screen | Element IDs |
| --- | --- |
| `title`, `pause`, `game_over` | `new_game`, `continue`, `resume`, `quit`, `quit_title` |
| `load`, `save` | list `slots`, text `status` |
| `settings` | one button per setting `id` |

Other screens, such as `credits`, and moves between screens use `target` and
`back`. `parse_menu_settings` reads
`{"settings": [{"id", "label", "values", "default"}]}` (`default` is optional).
`serialize_settings` writes `{"format_version": 1, "values": {id: value}}`.

The demo layouts, including the inventory screens, are designed for a 320x180
canvas at UI scale 1. They need not fit at larger scales: a game that raises the
scale supplies a larger canvas or its own layouts.

`InventoryUi` (Phase 16.2) requires these screens and element IDs. Buttons to
`equipment`, `storage` and back are ordinary `target` / `back` buttons.

| Screen | Lists | Texts set | Buttons acted on |
| --- | --- | --- | --- |
| `inventory` | `items` | `weight`, `capacity`, `detail`, `description`, `status` | |
| `item_actions` | | `title`, `weight`, `capacity`, `detail`, `description`, `status` | `use`, `equip`, `drop`, `drop_all`, `transfer` |
| `equipment` | `slots` | `weight`, `detail`, `description`, `status` | |
| `storage` | `stored` | `weight`, `capacity`, `detail`, `description`, `status` | |

## Music (Phase 18.4)

The common asset document of kind `music_definition` with an added `music`
object; every field is required. Positions and lengths are in ticks, 96 to a
quarter note.

- `tempo_bpm` (20-400, quarter notes a minute), `beats_per_bar` (1-32),
  `beat_unit` (1, 2, 4, 8, 16).
- `loop_start`, `loop_end`: both 0 for no loop; otherwise start before end,
  within the song.
- `patterns` (1-256): `length`, and `notes` of `start`, `length` (at least 1,
  ending within the pattern), `note` (MIDI 0-127), `velocity` (1-127). Time with
  no note is a rest.
- `tracks` (1-64): `name`, `instrument` (asset id, also listed as a dependency
  with role `instrument`), `volume` (0-1), `pan` (-1 to 1), and `arrangement` of
  `pattern` (index) and `start`. The song ends where its last pattern ends.
  A song plays at most 65536 notes.

## Instruments and sound effects (Phase 18.3)

Both are the common asset document with one added object; every field is
required.

- Kind `instrument_definition`, object `instrument`: `waveform` (`pulse`,
  `triangle`, `sawtooth`, `sine`, `noise`), `pulse_duty` (0.05-0.95; 0.5 is
  square), `attack_ms`, `decay_ms`, `release_ms` (0-10000), `sustain` and
  `volume` (0-1), `tune_cents` (-2400 to 2400), `vibrato_hz` (0-40),
  `vibrato_cents` (0-1200), `noise_seed` (unsigned 32-bit).
- Kind `sound_effect_definition`, object `sound_effect`: `note` (MIDI 0-127,
  69 is A4), `duration_ms` (1-10000), `slide_semitones` (-48 to 48). It has
  exactly one dependency with role `instrument`.

## Save games (Phase 18.7)

Compact UTF-8 JSON, separate from asset definitions, at most 64 MiB:
`{"format":"retroforge.save","version":1,"checksum":"<16 hex digits>","payload":{...}}`

`checksum` is FNV-1a (64-bit) of the compact payload. It detects accidental
damage, not deliberate edits.

`payload` holds:

- `characters`, `containers`: their own documents.
- `stores`: `reputation`, `quests`, `triggers` and, if the game uses them,
  `progression`, `skills`, `spells`, `effects`, each in its own format.
- `wallets`: owner ID to wallet document.
- `world`: `null`, or `current` section and `visited` sections with each
  remaining object's `x`, `y` and `active`.
- `positions`: character ID to `instance`, `x`, `y`.
- `variables`: `actor` (may be empty), `name`, `value` tagged with its type.
- `settings`: an object.
- `players`: `seats` (character ID or empty) and `companions`.

A newer `version` is refused. An older one needs a `SaveMigrations` step for
each version up to the current one; a step rewrites the payload only.

## Project file (Phase 19.1)

A project is a directory holding `retroforge.project.json`:

```json
{
  "format": "retroforge.project",
  "format_version": 1,
  "name": "My game"
}
```

Every `.json` file below it whose `format` is `retroforge.asset` is an asset of
the project; other valid JSON files are ignored. This is the minimum the editor
needs, not the full game definition of README section 25.

## Capability registry (Phase 19.2)

`docs/ai/capabilities.json` is UTF-8 JSON with `format`
`retroforge.capabilities` and `format_version` 1. See
`docs/ai/CAPABILITIES.md`.
