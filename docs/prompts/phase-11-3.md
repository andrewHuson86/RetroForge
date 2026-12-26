# Phase 11.3 — Currency

Read: `README.md` step 11.3, `docs/ARCHITECTURE.md` item and inventory sections,
and `engine/inventory.*`.

## Do
- Implement configurable currency with everything listed in step 11.3:
  denominations, definitions, balances, transfers, limits and conversion.
- Allow dedicated balances or ordinary item definitions; hardcode no names.
- Make operations atomic and guard against overflow.
- Serialize definitions and balances.

## Out of scope
Shops, equipment, containers and UI.

## Done when
Headless tests cover the step 11.3 checkpoints, Debug and Release pass, docs are
updated and the next task file exists. This ends Phase 11: the next task is its
review against the roadmap.
