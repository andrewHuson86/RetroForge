# Phase 14.6 — Reputation, quest and event integration

Read the full Phase 14 requirements and inspect completed implementations of
Phases 14.1–14.5. This is an integration milestone, not an excuse to replace
working subsystem designs.

## Scope

Prove end-to-end flows across reputation, quests, events and triggers:

- Reputation thresholds make quests available.
- Events change reputation and produce value/level/threshold notifications.
- Interactions, items, locations and world events advance quest objectives.
- Quest step/objective completion dispatches triggers and starts events.
- Events create runtime quests and add runtime steps/objectives.
- Runtime-created quest steps register triggers that dispatch events.
- Quest rewards change reputation and unlock further quests.
- Save/restore preserves reputation, quest progress, runtime-created content,
  trigger state and documented pending/delayed execution behaviour.

Add integration tests for deterministic ordering, reentrancy, duplicate
notification delivery, duplicate reward prevention, failures, event cycles and
persistence. Confirm all subsystem dependencies remain one-way.

## Completion

Run available Debug and Release builds/tests. Update architecture, API and
data-format docs to reflect actual public interfaces. Record exact checks and
limitations. Do not mark Phase 14 complete if an integration path or required
persistence behaviour remains unimplemented.
