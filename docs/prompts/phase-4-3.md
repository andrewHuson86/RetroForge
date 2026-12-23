# Phase 4.3: Input and frame timing

Read: `window_system.hpp/.cpp`, the launcher `main.cpp`, `tests/unit/CMakeLists.txt`.

## Build
- A fixed-step clock (default 60 Hz) with an accumulator and a cap on catch-up
  steps. Tests supply elapsed time directly.
- Keyboard state: held, pressed and released, mapped to named actions.
- Keep one SDL event loop in `WindowSystem::poll_events()`.
- Clear held keys on focus loss. Ignore key repeat.
- A press must not be lost on a frame with zero simulation steps, or repeated on
  a frame with several.
- Demo: the test sprite moves at the same speed at any frame rate. Escape exits.

## Out of scope
Controllers, rebinding UI, multiplayer (Phase 15).

## Done when
All tests pass in Debug and Release, the demo works, and docs are updated.
