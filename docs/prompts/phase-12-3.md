# Phase 12.3 — Character definitions and runtime

Read: `README.md` step 12.3, the equipment and inventory sections of
`docs/ARCHITECTURE.md`, `equipment.*`, `inventory.*` and `movement_capability.hpp`.

## Do
- Add data-driven character definitions, separate from runtime instances, with
  everything listed in step 12.3.
- Give each character its inventory and equipment. Pass base statistics to
  `Equipment` as attributes and combine them with `Equipment::summary()`.
- Save and restore character state. `Equipment` has no save or load yet; add it
  without allowing an item to be both worn and held.
- Provide interfaces for AI and human control.

## Out of scope
Multiplayer, running effects and UI.

## Done when
Headless tests cover the step 12.3 checkpoints, Debug and Release pass, docs are
updated and the next task file (the Phase 12 review) exists.
