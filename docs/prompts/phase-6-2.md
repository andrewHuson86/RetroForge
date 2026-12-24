# Phase 6.2: Animation runtime controller

Read: `README.md` step 6.2, `animation_definition.*`, `frame_clock.*`,
`sprite.*`, the launcher `main.cpp`, `tests/unit/test_animation.cpp`.

## Build
- An engine controller: start, stop, pause, resume, restart and change
  animation.
- Advance by elapsed simulation time, not rendering frame rate. Honour looping,
  direction and completion behaviour.
- Report entered-frame events, none skipped or repeated, however the elapsed time
  is split. One update may cross several frames.
- Expose the current frame's sprite ID. Demo: one animated sprite.

## Decide
- Definitions use milliseconds and the step is in nanoseconds: keep the
  remainder so timing does not drift.
- Ping-pong: whether end frames repeat, and when a one-shot finishes.
- A very large elapsed time must not loop without bound.

## Out of scope
Transitions, per-direction sets, editor.

## Done when
Exact frame timing, events, looping and completion are tested with simulated
time, tests pass in Debug and Release, and docs are updated.
