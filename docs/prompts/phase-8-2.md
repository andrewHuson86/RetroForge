# Phase 8.2: Character movement

Read: `README.md` step 8.2, `collision.*`, `components.*`,
`component_manager.*`, `frame_clock.*`, `input.*`, `runtime/game_launcher`.

## Build
- Four and eight direction movement with normalized diagonals.
- Configurable speed, acceleration and deceleration.
- Collision resolution against solid colliders (triggers never block). Use
  `CollisionSystem::sweep`.
- Movement state and capability flags.
- Abstract movement commands, with no dependency on keyboard input.
- An interface for later jumping, swimming, climbing and modifiers.

## Decide
- How `MovementComponent` is extended.
- Sliding along walls, contact precision in float, and already overlapping bodies.
- Order in which several movers are resolved.
- Whether the demo uses the controller.

## Out of scope
The advanced movement modes (8.3), tiles and maps (phase 9).

## Done when
Blocking, sliding, diagonals, speed and determinism under fixed ticks are tested
headlessly, tests pass in Debug and Release, and docs are updated.
