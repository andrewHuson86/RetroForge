# Phase 10.2 — Complete world maps

Read: `README.md` Phase 10 Step 10.2, `docs/ARCHITECTURE.md` Phase 10.1,
`MapPieceDefinition` and map runtime code.

## Do
- Implement world assembly and placement of reusable map piece definitions.
- Support named connections, entry/exit transitions, map coordinates,
  named locations and world-level object references.
- Preserve character state across transitions and load/unload map sections.
- Keep mutable state per placed instance; do not mutate shared definitions.

## Done when
Headless tests load two connected pieces, validate invalid connections,
preserve player state across transitions and prove repeated transitions do not
duplicate entities. Debug and Release pass, and docs are updated.
