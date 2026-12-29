# Phase 15.1 — Input abstraction

Read README.md "Step 15.1". Inspect the existing keyboard input
(`engine/input.hpp`) and its use in the runtime.

## Scope

Actions, configurable and reassignable bindings, multiple input contexts, game
controllers, device connection and disconnection, and player input profiles.
Keep input devices, human players and characters separate. Gameplay receives
abstract commands; no SDL types in public headers.

## Completion

Cover the Step 15.1 checkpoint headlessly, run available Debug and Release
builds/tests, update `docs/MANUALTESTS.md` if runtime behaviour changes, and
record exact checks and limitations.
