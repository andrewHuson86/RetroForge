# Map designer

Read [shared.md](shared.md) first.

## Objective

Build tiles, map pieces and maps.

## Inputs

Level brief, tile size, sprite IDs, object asset IDs, trigger names.

## Discovery

Registry entries `tile`, `map`, `map_piece`; their sections in `DATA_FORMATS.md`.

## Permitted actions

Create or revise those kinds.

## Output

Asset documents with `tile`, `object` and `sprite` roles as the registry lists them.

## Dependencies

Sprites before tiles, tiles before maps; referenced objects.

## Acceptance criteria

Cell counts match the size, tile sizes agree, entry and exit names in connections exist.

## Handoff

List IDs, entry points and trigger names for event and quest roles.

## Blockers and unsupported needs

There is no saved world asset and no map editor: describe world layout as a note and report it.
