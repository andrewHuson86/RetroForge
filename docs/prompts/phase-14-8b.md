# Phase 14.8b — Timed and periodic effects

Read README.md "Step 14.8" (effects and checkpoint) and the skill and effect
sections of `docs/ARCHITECTURE.md` and `docs/DATA_FORMATS.md`. Inspect
`SkillStore`, character statistics and health, domain notifications and trigger
categories.

## Scope

Reusable effect definitions (immediate, timed, periodic); stacking, refresh,
replacement, dispelling and expiry; deterministic update order; applied, changed,
ticked, expired and removed notifications with guards against recursive chains;
save/restore of remaining time. Effects must not call the event interpreter or
remove learned abilities.

## Later (14.8c)

Spells: permanent and temporary access, targeting, range, costs, charges,
cooldowns, attack and world-object use, and shared result contracts with items.
Also the skill node requirements and costs that 14.8a leaves to game conditions
(statistics, quests, inventory, items, currency). Then close 14.8 on the roadmap.
