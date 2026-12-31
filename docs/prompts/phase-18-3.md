# Phase 18.3 — Procedural synthesizer and instruments

Read README.md "Step 18.3" and section 8.1. Inspect
`engine/core/include/retroforge/engine/audio.hpp`, `engine/core/src/audio.cpp`,
`tests/unit/test_audio.cpp` and the asset definition codec in `shared/core`.

## Scope

Square/pulse, triangle, sawtooth, sine and noise sources; ADSR envelopes;
tuning; pulse duty; vibrato; instrument and sound-effect definitions that save
and reload; a way to generate and preview short effects. Synthesis is
deterministic where configured. Keep the rules for `AudioSource::render` and
use the existing voices and buses.

## Completion

Cover the Step 18.3 checkpoint with tests that need no device, run available
Debug and Release builds/tests, update docs and `docs/MANUALTESTS.md`, and record
exact checks and limitations.
