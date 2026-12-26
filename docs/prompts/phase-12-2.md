# Phase 12.2 — Equipment runtime

Read: `README.md` section 13 and step 12.2, the equipment and inventory sections
of `docs/ARCHITECTURE.md`, `equipment_definition.*` and `inventory.*`.

## Do
- Equip, unequip and swap equipment in the slots of a layout.
- Enforce requirements, slots and restrictions.
- Derive statistics, weight and durability state.
- Report equip and unequip events.
- Never lose or duplicate an item when a transfer fails.

## Out of scope
Character definitions (12.3), running effects and UI.

## Done when
Headless tests cover the step 12.2 checkpoints, Debug and Release pass, docs are
updated and the next task file exists.
