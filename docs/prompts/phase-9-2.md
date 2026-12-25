# Phase 9.2: Map data and rendering

Read: `README.md` step 9.2, `tile_definition.*`, `engine/tile.*`,
`pixel_art_renderer.*`, `sprite.*`, `collision.*`, `movement.*` and their tests,
`samples/tiles/`, `docs/DATA_FORMATS.md`.

## Build
- Map definition and codec: configurable size, tile placement, multiple layers,
  visual order, collision layers, object placement references, metadata.
- Runtime map loading, unloading and rendering of visible tiles only.
- A test map with several visual and collision layers.

## Decide
- How tile collision reaches `CollisionSystem` (it compares every pair).
- Where tile movement effects are applied and removed.
- How map layer order relates to `TileData::layer`.

## Out of scope
Map pieces and world transitions (Phase 10).

## Done when
Maps save and load, layer order and collision layers work, off-screen tiles are
not drawn, tests pass in Debug and Release, and docs are updated.
