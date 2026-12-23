# Phase 5.2: Sprite definitions and rendering

Read: `resource_manager.hpp`, `pixel_art_renderer.hpp/.cpp`, `asset_model.hpp`,
`json_asset_definition_codec.hpp/.cpp`, `built_in_validators.hpp`, the launcher
`main.cpp`, `tests/unit/test_resource_manager.cpp`.

## Build
- Sprite definitions, kept separate from loaded textures: individual image or
  sprite-sheet region, source rectangle, display size, origin, rendering offset,
  horizontal and vertical flip, and asset ID references.
- Draw a sprite from its definition, with transparency.
- Demo: several sprites and sprite-sheet regions.

## Out of scope
Animation (6), sprite editor (20), rotation.

## Done when
Selection, transparency, position, flipping and scaling are covered by headless
tests, tests pass in Debug and Release, and docs are updated.
