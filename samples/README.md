# RetroForge Item Collection

## Contents

A cohesive classic 16-bit fantasy RPG sample collection built from RetroForge's documented asset contracts.

- 23 `item_definition` assets: 8 equippable items, 8 usable consumables, 4 valuables/quest items, and 3 currency denominations.
- 8 `equipment_definition` assets.
- 1 `equipment_layout`.
- 1 `currency_definition`.
- 2 `container_definition` assets.
- 8 `effect_definition` assets supporting the consumables.

Total: **43 RetroForge asset definition JSON files**.

## Intended use

Reusable project content: item, equipment, currency, container and effect definitions. Mutable inventory, wallet, container-instance and save-game state are not included.

## Folder guide

- `items/`: item definitions grouped by category.
- `equipment/equipment_layout.json`: shared equipment slots and categories.
- `equipment/definitions/`: equipment definitions referencing their item and layout.
- `currency/`: currency definition and denomination references.
- `containers/`: reusable container definitions and their content/key references.
- `effects/`: immediate beneficial health effects referenced by consumables.
- `CATALOG.md`: human-readable item balance catalog.

## Dependencies and IDs

All asset IDs are deterministic UUIDv5 identifiers derived from this collection's namespace and stable internal keys. Re-running the generator with the same keys preserves IDs. Every declared dependency points to an asset included in this package. No external sprite, texture, icon, audio or animation dependencies are declared.

## RetroForge compatibility

Targets the public `main` branch capability registry revision 6 and schema version 1.0.0 for each asset kind. Uses the `retroforge.asset` JSON envelope and the implemented `item_definition`, `equipment_definition`, `equipment_layout`, `currency_definition`, `container_definition`, and `effect_definition` formats.

This is intended to be **format-compatible**. Runtime/gameplay compatibility is not claimed: the editor cannot create/import assets, texture runtime loading is not established, and a command-line asset validator is not available.

## Design notes

- Classic fantasy RPG theme with a consistent progression of item values and equipment statistics.
- The eight equippable items each have one equipment definition and reference the shared layout.
- Consumables use self-targeted item-use definitions with referenced immediate health effects.
- Currency uses copper (1), silver (10) and gold (100) denominations.
- The unlocked traveller's chest has explicit starting-content dependencies.
- The old strongbox is locked and references the rusty key; its key is not also listed as starting content.
- No inventory or save-state documents are included.

## Validation performed

- Parsed every JSON file with Python's standard JSON parser.
- Checked required common asset envelope fields and schema version.
- Checked canonical UUID syntax and uniqueness.
- Checked item stack, quantity and durability constraints.
- Checked equipment item/layout dependency roles and slot/category alignment.
- Checked currency denomination uniqueness, positive values and base denomination.
- Checked container content/key dependency roles and targets.
- Checked item-use effect references.
- Checked every dependency target exists within this package.

These are independent structural checks, **not** execution of RetroForge's C++ codecs or runtime.

## Known limitations

- No item icons, world sprites, textures or other binary media are included; repository media import and runtime image-loading support is partial.
- Equipment statistics and item values are sample balance decisions and should be tuned for the target game.
- Effect action semantics are schema-level references; runtime behavior has not been exercised in a game.
- The exact Git commit SHA could not be independently retrieved in this environment. The live `main` branch capability registry reports revision 6.
