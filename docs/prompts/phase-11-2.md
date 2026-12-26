# Phase 11.2 — Inventory subsystem

Read: `README.md` section 12 and step 11.2, and `item_definition.*` and
`engine/item.*`.

## Do
- Implement the reusable inventory with the restrictions and operations listed in
  step 11.2, including `max_quantity` and `stack_limit`.
- Make operations atomic: a failed one changes nothing.
- Notify of successful changes.
- Serialize inventories, including item instance identity and durability.

## Out of scope
Currency, equipment, containers and UI.

## Done when
Headless tests cover the step 11.2 checkpoints, Debug and Release pass, docs are
updated and the next task file exists.
