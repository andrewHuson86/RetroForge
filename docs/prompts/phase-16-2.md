# Phase 16.2 — Inventory and equipment interface

Read README.md "Step 16.2". Inspect `engine/ui.hpp`, `engine/inventory.hpp`,
`engine/equipment.hpp`, `engine/item_use.hpp` and the runtime.

## Scope

Item listing, selection, descriptions, quantities, weight, capacity, use,
dropping, equipment slots, equipping, unequipping and transfer, using the
existing interfaces. The UI never keeps its own authoritative inventory state:
refill it with `Ui::set_items` and `Ui::set_text` after changes.

## Completion

Cover the Step 16.2 checkpoint (including rejected operations) headlessly, run
available Debug and Release builds/tests, update `docs/MANUALTESTS.md` if runtime
behaviour changes, and record exact checks and limitations.
