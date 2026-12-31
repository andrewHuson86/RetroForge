# Phase 18.7 — Save-game system

Read README.md "Step 18.7". Inspect the existing serializers (inventory,
equipment, reputation, quest, trigger and progression state), `character.hpp`,
`container.hpp`, `world.hpp` and the filesystem utilities in `shared/core`.

## Scope

Runtime save and restore of the state listed in Step 18.7, separate from asset
definitions, with format versioning, safe file writing and a migration
interface. Save only when `EventInterpreter::idle()` is true. Reuse existing
serializers. No editor dependencies.

## Completion

Cover the Step 18.7 checkpoint, including corrupted files and version
mismatches, with tests that need no device, run available Debug and Release
builds/tests, update docs and `docs/MANUALTESTS.md`, and record exact checks and
limitations.
