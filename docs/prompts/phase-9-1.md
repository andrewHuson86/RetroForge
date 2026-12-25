# Phase 9.1: Tile definitions

Read: `README.md` step 9.1, `asset_model.*`, `sprite_definition.*`,
`json_asset_definition_codec.*`, `built_in_validators.*`,
`asset_dependency_resolver.*` and their tests, `docs/DATA_FORMATS.md`.

## Build
- Tile definitions: ID, sprite reference, dimensions, visual and collision
  properties, terrain type, movement modifiers, layer classification, optional
  interaction properties.
- Visual and collision definitions configurable independently.
- Sample tile assets.

## Decide
- How tile movement modifiers map to `MovementEffect` or `MovementModifier`.
- How a tile marks swim and climb areas (now `MovementAreaComponent`).

## Out of scope
Map data and rendering (9.2).

## Done when
Definitions save and load, missing sprite references are detected, collision
properties validate, tests pass in Debug and Release, and docs are updated.
