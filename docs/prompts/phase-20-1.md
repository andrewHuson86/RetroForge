# Phase 20.1 Asset manager

Implement the asset manager editor (README.md "Step 20.1") on the common editor
framework in `editors/`.

## Scope

- Import, organize, preview, identify and validate project assets.
- Search, filters, asset categories, dependency inspection, duplicate detection.
- Reuse `AssetOperations`, the shared widgets and shared validators. `remove` and
  `import_media` are unsupported today; implement what this step needs there,
  not in the UI, and keep writes inside the project.
- Keep the capability registry, `docs/API_CONTRACTS.md` and
  `docs/MANUALTESTS.md` in step.

## Checkpoint

Import and locate assets, preview files, detect duplicates and validate
references, with tests that run without a display.

Textures name their image with `texture.file` (`docs/DATA_FORMATS.md`), which
media import must write. Split the step if it is too large for one task.

## Remaining

Show the assets that depend on the selected one (`AssetInfo::dependents` logic,
display-free) in the Inspector, then review the scope above.
