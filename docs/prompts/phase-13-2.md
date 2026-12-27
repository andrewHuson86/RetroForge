# Phase 13.2 — Chests and containers

Read: `README.md` step 13.2, the Phase 11 and 13.1 sections of
`docs/ARCHITECTURE.md`, `inventory*`, `item*` and `interaction.*`.

## Do
- Add container definitions and runtime instances on the inventory framework,
  with everything listed in step 13.2: automatic collection, selective and
  two-way transfer, locks and keys, persistent contents, opening state,
  animation references and interaction events.
- Expose contents through a stable interface for the future UI.
- Open containers through `InteractionSystem`.

## Out of scope
UI and the event system (Phase 14).

## Done when
Headless tests cover the step 13.2 checkpoints, Debug and Release pass, docs are
updated and the next task file exists.
