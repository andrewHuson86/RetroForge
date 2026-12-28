# Phase 14.8 — Skill trees, abilities, spells and spell effects

Read README.md "Step 14.8" (the full requirements and checkpoint) and the skill
and effect sections of `docs/ARCHITECTURE.md` and `docs/DATA_FORMATS.md`.
Inspect the progression (`ProgressionStore`, its `ability` reward handler and
skill points), character, inventory, notification, event action and trigger
contracts.

## Scope

Reusable definitions for skill trees, abilities, spells and effects;
per-character learned state; spell use; timed and periodic effects; typed
notifications; save/restore. Spending skill points needs a new progression
operation. Effects must not call the event interpreter. Crafting belongs to
14.9. Consider delivering in smaller slices if one change would be too large to
review.

## Completion

Test every checkpoint item headlessly, run available Debug and Release
builds/tests, update the docs and record exact checks and limitations.
