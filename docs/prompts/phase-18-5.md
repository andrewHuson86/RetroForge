# Phase 18.5 — Dynamic music, transitions, and processing

Read README.md "Step 18.5" and section 8.1. Inspect `audio.hpp`,
`sequencer.hpp`, their sources and `tests/unit/test_sequencer.cpp`.

## Scope

Immediate switching, fades, crossfades, switching at a bar or loop boundary,
playback-rate and pitch changes, loop-region changes, and filters, delay/echo,
reverb, distortion and bit/sample-rate reduction, controllable while playing.
The transport currently holds one song; crossfading needs two.
`AudioSource::render` rules apply.

## Completion

Cover the Step 18.5 checkpoint, including transition cancellation and
replacement, with tests that need no device, run available Debug and Release
builds/tests, update docs and `docs/MANUALTESTS.md`, and record exact checks and
limitations.
