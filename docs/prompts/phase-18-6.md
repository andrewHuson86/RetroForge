# Phase 18.6 — Gameplay and event integration

Read README.md "Step 18.6" and section 8.1. Inspect `audio.hpp`,
`sequencer.hpp`, `audio_effects.hpp`, the event actions and interpreter, and
their tests.

## Scope

Engine-owned audio commands for gameplay and data-driven events: sound effects;
music start, stop, pause, resume and switch; tempo and loop region; bus control;
fades and crossfades; effects. Define repeated-trigger behaviour
(`play_music`/`switch_music` currently always restart) and structured errors for
missing or incompatible audio references. No editor dependencies.

## Completion

Cover the Step 18.6 checkpoint with tests that need no device, run available
Debug and Release builds/tests, update docs and `docs/MANUALTESTS.md`, and record
exact checks and limitations.
