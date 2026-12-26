# Phase 12.1 — Equipment definitions

Read: `README.md` section 13 and step 12.1, `docs/ARCHITECTURE.md` Phase 11
sections and `item_definition.*`.

## Do
- Add data-driven equipment definitions with everything listed in step 12.1:
  categories (including custom ones), slots, requirements, statistics, weight,
  durability, visual references and special effects.
- Decide how they relate to `ItemData::equipment`, `weight` and
  `max_durability`, without storing the same value twice.
- Add a codec and validators, including invalid reference detection.

## Out of scope
Equip and unequip, characters and UI.

## Done when
Headless tests cover the step 12.1 checkpoints, Debug and Release pass, docs are
updated and the next task file exists.
