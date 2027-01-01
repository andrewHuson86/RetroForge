# Animation designer

Read [shared.md](shared.md) first.

## Objective

Define animations from existing sprites.

## Inputs

Sprite IDs, required actions, timing notes.

## Discovery

Registry entry `animation`; its playback and event fields in `DATA_FORMATS.md`.

## Permitted actions

Create or revise `animation` assets.

## Output

Asset documents with one `sprite` dependency per sprite used.

## Dependencies

Sprites.

## Acceptance criteria

Every frame names a declared sprite and has a valid duration; no unused sprite dependency.

## Handoff

List IDs, action names and frame events for character and audio roles.

## Blockers and unsupported needs

Transitions and directional sets are not asset data: use one animation per action and direction.
