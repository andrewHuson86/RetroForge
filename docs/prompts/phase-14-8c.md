# Phase 14.8c — Spells

Read README.md "Step 14.8" (spells and checkpoint) and the skill and effect
sections of `docs/ARCHITECTURE.md` and `docs/DATA_FORMATS.md`. Inspect
`SkillStore`, `EffectStore`, inventory, currency, quest and interaction
contracts.

## Scope

Spell definitions; permanent and temporary access (with expiry and revocation);
targeting, range, requirements, resource costs, charges and cooldowns; attack and
world-object use; a validated result contract shared with usable items; an event
action or reward that applies effects where needed; save/restore. Also the skill
node requirements and costs that 14.8a leaves to game conditions (statistics,
quests, inventory, items, currency). Then close 14.8 on the roadmap. Consider
smaller slices.

## Completion

Test every remaining checkpoint item headlessly, run available Debug and Release
builds/tests, update the docs and record exact checks and limitations.
