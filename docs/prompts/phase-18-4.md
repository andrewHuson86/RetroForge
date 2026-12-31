# Phase 18.4 — Music sequencer and transport

Read README.md "Step 18.4" and section 8.1. Inspect `audio.hpp`, `synth.hpp`,
their sources, `synth_definition.hpp` and `tests/unit/test_audio.cpp`.

## Scope

Music data (tracks, patterns, notes, rests, velocity, tempo, time signature,
arrangement, loop region) that saves and reloads, and a sequencer with play,
pause, resume and stop. Notes use instruments and the music bus. Schedule on the
audio thread with sample accuracy; `AudioSource::render` rules apply. Tempo
changes must not change pitch.

## Completion

Cover the Step 18.4 checkpoint with tests that need no device, run available
Debug and Release builds/tests, update docs and `docs/MANUALTESTS.md`, and record
exact checks and limitations.
