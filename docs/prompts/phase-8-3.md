# Phase 8.3: Advanced movement capabilities

Read: `README.md` step 8.3, `movement.*`, `components.*`, `collision.*`,
`test_movement.cpp`.

## Build
- Modes: walking, running, jumping, falling, swimming, climbing.
- Slowed movement, temporary restrictions, modifiers that combine predictably.
- Capability requirements per mode; invalid transitions are rejected (`Result`).
- A documented interface for events and equipment to change modes.
- Configurable parameters; no hardcoded jump physics.

## Decide
- What jumping and falling mean in a top-down and a side-view game.
- How swimming and climbing areas are detected before tiles exist (triggers).
- Whether timed restrictions live in the system or in their owner.

## Out of scope
Tiles and maps (phase 9), events (14), equipment (12).

## Done when
Each mode has isolated headless tests, existing movement tests pass in Debug and
Release, and docs are updated. This ends phase 8, so a review comes next.
