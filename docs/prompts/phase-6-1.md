# Phase 6.1: Animation definitions

Read: `README.md` section 9 and step 6.1, `sprite_definition.*`,
`json_asset_definition_codec.*`, `validation.hpp`, `asset_model.hpp`,
`asset_dependency_resolver.hpp`, `tests/unit/test_sprite.cpp`.

## Build
- Animation definitions in shared core: ID and name, frames that reference sprite
  asset IDs, a duration per frame, looping or one-shot, playback direction,
  optional named events, and completion behaviour.
- Explicit timing in integer units. Any frame count and speed.
- A JSON codec and an `IObjectValidator`.
- Detect missing sprite references.

## Decide
- Frames may repeat a sprite, but metadata rejects duplicate dependencies: list
  each sprite once and have frames refer to it.

## Out of scope
Runtime playback (6.2), transitions, per-direction sets, editor.

## Done when
Valid animations load and round-trip, missing frames and invalid durations are
rejected, tests pass in Debug and Release, and docs are updated.
