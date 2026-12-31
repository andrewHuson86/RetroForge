# Phase 18.2 — Mixer, voices and sample playback

Read README.md "Step 18.2" and section 8.1. Inspect
`engine/core/include/retroforge/engine/audio.hpp`, `engine/core/src/audio.cpp`,
`tests/unit/test_audio.cpp` and the resource manager.

## Scope

Mixing and voice management in `AudioProcessor`; playback of processed sample
assets; music, effects, ambience and UI buses; per-voice and per-bus volume and
pan; looping; play, stop, pause and resume; priority and predictable voice
limits. Sample storage must outlive its use on the audio thread, and must not be
freed there. Keep the rules for `AudioSource::render`. Synthesis is Phase 18.3.

## Completion

Cover the Step 18.2 checkpoint with tests that need no device, run available
Debug and Release builds/tests, update docs and `docs/MANUALTESTS.md`, and record
exact checks and limitations.
