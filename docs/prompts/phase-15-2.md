# Phase 15.2 — Player and character assignment

Read README.md "Step 15.2". Inspect `engine/input_system.hpp`, the runtime and
the character, inventory and movement contracts.

## Scope

Human player registration and removal, character assignment and switching,
direct and AI control, follow and stay, follow target selection. Support
single-player with an optional second player, and two-player-required games
played by one human or two. Joining or leaving never resets or duplicates
character state. Link a human player to an `InputPlayerId`; `InputSystem` does
not know about characters. There is no switch action yet.

## Completion

Cover the Step 15.2 checkpoint headlessly, run available Debug and Release
builds/tests, update `docs/MANUALTESTS.md` if runtime behaviour changes, and
record exact checks and limitations.
