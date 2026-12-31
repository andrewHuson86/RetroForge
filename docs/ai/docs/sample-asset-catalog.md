# Sample Asset Catalog

## Scope

This catalog inventories the JSON files currently present under [`samples/`](../../../samples/). It describes the sample documents and their declared dependency relationships; it is not a claim that every sample is loaded by a test or consumed by a complete runtime/editor workflow.

The samples use the common `retroforge.asset` JSON envelope. See [Data Formats](../../../docs/DATA_FORMATS.md) for the authoritative envelope and per-kind field rules. The sample files are the source of truth for the concrete IDs, values, and links shown here.

## Inventory

There are currently 19 sample JSON files in five directories.

### Tileset and tile visuals — `samples/tiles/`

| File | Kind | Declared dependency | Demonstrated role |
|---|---|---|---|
| [tileset.texture.json](../../../samples/tiles/tileset.texture.json) | `texture` | None | Metadata definition referenced by the sample sprites. It does not include an image file or image path. |
| [grass.sprite.json](../../../samples/tiles/grass.sprite.json) | `sprite` | `texture` → tileset texture | 16×16 source region at (0, 0). |
| [mud.sprite.json](../../../samples/tiles/mud.sprite.json) | `sprite` | `texture` → tileset texture | 16×16 source region at (16, 0). |
| [wall.sprite.json](../../../samples/tiles/wall.sprite.json) | `sprite` | `texture` → tileset texture | 16×16 source region at (32, 0). |
| [water.sprite.json](../../../samples/tiles/water.sprite.json) | `sprite` | `texture` → tileset texture | 16×16 source region at (48, 0). |
| [ladder.sprite.json](../../../samples/tiles/ladder.sprite.json) | `sprite` | `texture` → tileset texture | 16×16 source region at (64, 0). |
| [sign.sprite.json](../../../samples/tiles/sign.sprite.json) | `sprite` | `texture` → tileset texture | 16×16 source region at (80, 0). |
| [grass.tile.json](../../../samples/tiles/grass.tile.json) | `tile` | `sprite` → grass sprite | Visible ground tile; no collision. |
| [mud.tile.json](../../../samples/tiles/mud.tile.json) | `tile` | `sprite` → mud sprite | Ground tile; movement scale 0.5 and blocks run/jump; no collision shape. |
| [wall.tile.json](../../../samples/tiles/wall.tile.json) | `tile` | `sprite` → wall sprite | Solid ground tile with whole-tile collision bounds. |
| [water.tile.json](../../../samples/tiles/water.tile.json) | `tile` | `sprite` → water sprite | Trigger tile whose movement area is swimming. |
| [ladder.tile.json](../../../samples/tiles/ladder.tile.json) | `tile` | `sprite` → ladder sprite | Trigger tile whose movement area is climbing. |
| [sign.tile.json](../../../samples/tiles/sign.tile.json) | `tile` | `sprite` → sign sprite | Decoration tile with solid partial bounds and a `read` interaction. |

All six tile definitions are 16×16. Sprite source rectangles and tile behavior are data definitions; these files do not provide the actual tileset pixels.

### Map — `samples/maps/`

| File | Kind | Declared dependencies | Demonstrated role |
|---|---|---|---|
| [meadow.map.json](../../../samples/maps/meadow.map.json) | `map` | Six `tile` references: grass, mud, wall, water, ladder, and sign | 12×8 map with four layers (`floor`, `terrain`, `ladders`, `overhang`), visual/collision flags, tile-cell indices, and a `music=none` property. |

The map's cell values are one-based indices into its ordered `tile` dependency list; zero represents an empty cell. Its layer cell arrays each contain 96 entries (12×8). See the map section of [Data Formats](../../../docs/DATA_FORMATS.md) for the full contract.

### Reusable map piece — `samples/map_pieces/`

| File | Kind | Declared dependencies | Demonstrated role |
|---|---|---|---|
| [stone_room.map_piece.json](../../../samples/map_pieces/stone_room.map_piece.json) | `map_piece` | None | An 8×6 embedded map with one ground layer, west/east entry and exit points, a named connection, environment strings, and a doorway trigger rectangle. |

The sample's embedded map has empty cells and no object placements. The entry/exit points, connection, environment, and trigger are map-piece data, not separate referenced assets in this file.

### Equipment and character definitions

| File | Kind | Declared dependencies | Demonstrated role |
|---|---|---|---|
| [default.equipment_layout.json](../../../samples/equipment/default.equipment_layout.json) | `equipment_layout` | None | Defines six slots (`main_hand`, `off_hand`, `head`, `body`, `accessory_1`, `accessory_2`) and five equipment categories. |
| [iron_sword.item.json](../../../samples/equipment/iron_sword.item.json) | `item_definition` | None | Defines a non-consumable, non-usable equipment item with value 120, weight 8, stack limit 1, and maximum durability 100. |
| [iron_sword.equipment.json](../../../samples/equipment/iron_sword.equipment.json) | `equipment_definition` | `item` → iron sword item; `layout` → default equipment layout | Defines main-hand placement, strength requirement 5, agility modifier −1, slash attack 12, and an equip effect. |
| [hero.character.json](../../../samples/characters/hero.character.json) | `character_definition` | `layout` → default equipment layout | Defines a sample hero with strength 5, max health 20, walk/run capabilities, talk/open interactions, follower behavior, max stacks 20, and max weight 100. |

The hero sample references the equipment layout but does not declare a sprite or animation dependency.

## Dependency overview

The sample set's main reference chains are:

```text
meadow.map
  └─ tile definitions (grass, mud, wall, water, ladder, sign)
       └─ sprite definitions (grass, mud, wall, water, ladder, sign)
            └─ tileset.texture

iron_sword.equipment
  ├─ item ──> iron_sword.item
  └─ layout ──> default.equipment_layout

hero.character
  └─ layout ──> default.equipment_layout
```

The map piece is independent in the current sample set. These are declared metadata dependencies, not proof that all assets are loaded together by a launcher or editor.

## What the tests demonstrate

The following test cases explicitly open sample files:

- [`test_tile_definition.cpp`](../../../tests/unit/test_tile_definition.cpp): iterates every file in `samples/tiles/`, selects the texture/sprite/tile codec by filename suffix, deserializes and registers each asset, checks that six tile assets were loaded, and verifies dependency resolution and tile references.
- [`test_map.cpp`](../../../tests/unit/test_map.cpp): loads the tile definitions and `meadow.map.json`, validates map references, checks that the sample has visual and collision layers, loads it into a `World`, and checks the resulting collider count.
- [`test_equipment.cpp`](../../../tests/unit/test_equipment.cpp): loads the default layout, iron sword item, and iron sword equipment definition, then checks equipment references.
- [`test_character.cpp`](../../../tests/unit/test_character.cpp): deserializes `hero.character.json`, serializes it again, reloads it, and compares the character data.

[`test_map_piece_definition.cpp`](../../../tests/unit/test_map_piece_definition.cpp) tests map-piece codec round-tripping and validation using an in-memory fixture; it does not load `stone_room.map_piece.json`. Likewise, the sample catalog is not evidence of a complete asset importer, project manager, editor workflow, or launcher composition.

## Maintenance notes

- Update this inventory when files are added, removed, or renamed under `samples/`.
- Verify dependency IDs and roles against the sample JSON itself; do not infer references from filenames alone.
- Keep the detailed schema rules in [Data Formats](../../../docs/DATA_FORMATS.md), and behavior claims grounded in the linked tests and implementation.
