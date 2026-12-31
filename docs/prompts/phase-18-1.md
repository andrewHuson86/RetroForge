# Phase 18.1 — Audio backend and real-time foundation

Read README.md "Step 18.1". Inspect the engine CMake files, the SDL window and
renderer code (for how SDL types stay private) and the runtime launcher.

## Scope

Engine-owned audio interfaces and the first SDL3 backend: device lifecycle,
format negotiation, ownership of real-time processing, bounded command
submission from the game thread and safe shutdown. No file I/O, blocking,
unbounded work or general logging in the audio callback. No SDL types in public
headers. Mixing and sample playback are Phase 18.2.

## Completion

Cover the Step 18.1 checkpoint without a real device (safe start and shutdown, a
test signal independent of frame rate, commands from the game thread, invalid
device or configuration), run available Debug and Release builds/tests, update
docs and `docs/MANUALTESTS.md` (audible test signal), and record exact checks
and limitations.
