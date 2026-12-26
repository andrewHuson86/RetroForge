# Phase 11.1 — Item definitions and instances

Read: `README.md` step 11.1, `docs/ARCHITECTURE.md` and `docs/DATA_FORMATS.md`
asset sections, and an existing definition and codec (`tile_definition.*`).

## Do
- Implement immutable item definitions (codec, validator) with every field
  listed in step 11.1.
- Keep item instances separate, with instance state such as durability and
  unique identity.
- Add `item_definition` checks to project validation where references need them.

## Out of scope
Inventory containers and later phases.

## Done when
Headless tests cover the step 11.1 checkpoints, Debug and Release pass, docs are
updated and the next task file exists.
