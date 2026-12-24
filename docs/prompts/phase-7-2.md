# Phase 7.2: Component framework

Read: `README.md` step 7.2 and section 10, `entity_manager.*`,
`identifiers.*`, `math.hpp`, `animation.hpp`, `sprite.hpp`.

## Build
- Component registration, attachment, removal, lookup and lifecycle.
- Initial components: transform, sprite renderer, animation controller,
  collider, movement controller, health, statistics, inventory reference,
  equipment reference, interaction, event receiver.
- Reject invalid duplicate components.
- Entity destruction releases components (use `set_destroy_handler`).

## Decide
- How custom component types are added.
- When a component added or removed during an update takes effect.
- Components depend on interfaces, not unrelated engine internals.

## Out of scope
Collision and movement behaviour (phase 8), inventory and equipment behaviour
(phases 11 and 12), a full ECS, editor.

## Done when
Add, remove, lookup, duplicate rejection, lifecycle and release on destruction
are tested headlessly, tests pass in Debug and Release, and docs are updated.
