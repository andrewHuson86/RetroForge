# Phase 13.1 — Interaction framework

Read: `README.md` step 13.1, the Phase 7, 8 and 12 sections of
`docs/ARCHITECTURE.md`, `components.*`, `character.*` and `collision*`.

## Do
- Add a reusable interaction framework: range, direction, availability, prompts,
  requirements, targets, events and multiple interaction types.
- Let characters interact with entities without knowing their concrete classes.
  Build on `InteractionComponent`, `CharacterReferenceComponent` and
  `Character::can_interact`.

## Out of scope
Chests and containers (13.2), the event system (Phase 14) and UI.

## Done when
Headless tests cover the step 13.1 checkpoints, Debug and Release pass, docs are
updated and the next task file exists.
