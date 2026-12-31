# Phase 19.1: editor application foundation

Build Step 19.1 in README.md "Phase 19" (SDL3 and Dear ImGui).

## Scope

- Main window, dockable panels, menus, toolbar.
- Project loading, asset browser, property inspector, preview viewport.
- File dialogs, log and error panels, selection, undo/redo, editor settings.
- Use the shared asset models and serialization; no editor-only copies.
- Engine code must not depend on editor code.

## Notes

- Dear ImGui is a new dependency: pin its version and record it in the
  third-party license inventory.
- Keep project, selection and undo/redo logic testable without a display.
- Add window checks to `docs/MANUALTESTS.md`.

## Checkpoint

The application launches, opens a project, shows test assets in the browser,
saves a property change, and undoes and redoes a basic edit.
