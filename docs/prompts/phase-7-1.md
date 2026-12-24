# Phase 7.1: Entity management

Read: `README.md` steps 7.1 and 7.2 and section 10, `identifiers.*`,
`asset_model.*`, `frame_clock.*`, `animation.hpp`.

## Build
- Engine entity management: create, destroy and look up entities.
- Stable runtime entity IDs, active/inactive state, entity metadata, lifecycle.
- Destruction requested during an update is safe.
- Deterministic update order.

## Decide
- Whether a runtime ID can be reused, and what a stale ID returns.
- What entities created during an update do in that update.
- What 7.2 components need from this interface.

## Out of scope
Components (7.2), collision, movement, a full ECS, editor.

## Done when
Creation, removal, ID uniqueness, safe destruction and update order are tested
headlessly, tests pass in Debug and Release, and docs are updated.
