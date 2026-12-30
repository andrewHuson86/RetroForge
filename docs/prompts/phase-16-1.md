# Phase 16.1 — Player-facing UI framework

Read README.md "Step 16.1". Inspect `engine/pixel_art_renderer.hpp`,
`engine/input_system.hpp`, `engine/sprite.hpp` and the runtime.

## Scope

Screens, elements, text, images, sprites, buttons, lists, selection, cursor,
focus, keyboard and controller navigation, and screen transitions. Keep it
separate from the Dear ImGui editor interfaces and data-driven where practical.
The renderer has no text drawing yet. Shared UI draws after `reset_view`.

## Completion

Cover the Step 16.1 checkpoint (rendering screens, keyboard and controller
navigation, changing screens, UI scaling) headlessly, run available Debug and
Release builds/tests, update `docs/MANUALTESTS.md` if runtime behaviour changes,
and record exact checks and limitations.
