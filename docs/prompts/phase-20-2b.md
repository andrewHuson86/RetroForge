# Phase 20.2b Sprite editor screen

Finish README.md "Step 20.2" in `editors/app`, using `sprite_editing.hpp`.

## Scope

- Image import, sprite creation, sheet region selection with a configurable
  grid, cropping, pixel-accurate zoom, transparency preview, origin adjustment
  and preview rendering.
- Palette metadata: define its format, then add it to the shared definition,
  codec, validation, capability registry and `docs/DATA_FORMATS.md`.
- Edits go through `Session` so undo, redo and save keep working.
- Keep asset rules out of the UI. Update `docs/API_CONTRACTS.md` and
  `docs/MANUALTESTS.md`.

## Checkpoint

Create, edit, save and reload a sprite in the editor, with logic tests that run
without a display.
