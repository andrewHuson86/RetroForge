# Phase 8.1: Collision system

Read: `README.md` step 8.1, `math.hpp` (`BoundingBox`), `components.*`,
`component_manager.*`, `entity_manager.*`.

## Build
- Axis-aligned overlap detection; solid and trigger collision.
- Collision layers and masks.
- Collision events and spatial queries.
- Keep detection independent of movement input.

## Decide
- How layers and masks extend `ColliderComponent`.
- Touching edges (`BoundingBox::intersects` currently excludes them).
- Event form and order (deterministic), and what spatial queries are offered.
- How the no-tunnelling checkpoint is met before movement exists.

## Out of scope
Movement controller and collision resolution for characters (8.2), movement modes
(8.3), tiles and maps (phase 9), event and trigger system (phase 14).

## Done when
Overlapping, touching, separated and filtered pairs are tested headlessly, trigger
and solid behave differently, tests pass in Debug and Release, and docs are
updated.
