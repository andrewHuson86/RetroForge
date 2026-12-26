# Phase 10.1 — Reusable map pieces

Read: `README.md` steps 10.1 and 10.2, `map_definition.*`, `test_map.cpp`,
`docs/ARCHITECTURE.md` sections for Phase 9.

## Do
- Map piece asset definition with JSON codec and validators: tile layers, object
  placements, entry points, exit points, named connections, environmental
  settings, trigger placements and metadata.
- Reuse the map layer and object types where they fit, without changing the
  saved map format.
- Definitions are immutable; instances refer to them by asset ID.
- Add sample map pieces.

## Out of scope
World assembly, transitions, placement offsets and runtime persistence (10.2).

## Done when
Headless tests show that pieces save and load, connections validate and several
instances refer to one definition independently. Debug and Release pass, and
docs are updated.
