# Phase 20.2 Sprite editor

Implement the sprite editor (README.md "Step 20.2") on the common editor
framework in `editors/`.

## Scope

- Image import, cropping, sprite-sheet region selection, transparency preview,
  origin adjustment, palette metadata, sprite IDs and preview rendering.
- A configurable grid and pixel-accurate zoom.
- Reuse `AssetOperations`, the shared widgets and shared validators. Keep asset
  rules out of the UI and writes inside the project.
- Keep the capability registry, `docs/API_CONTRACTS.md`, `docs/DATA_FORMATS.md`
  and `docs/MANUALTESTS.md` in step.

## Checkpoint

Create, edit, save and reload sprite definitions, with tests that run without a
display.

Split the step if it is too large for one task.
