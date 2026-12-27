# Phase 14.2 — Quest system

Read the Phase 14 requirements and corresponding architecture, API and
data-format contracts. Inspect the completed Phase 14.1 reputation interfaces
and existing character, inventory, currency and serialization APIs.

## Scope

Implement the quest system independently of the event interpreter.

- Separate immutable reusable quest definitions from mutable runtime instances.
- Support stable quest, step and objective IDs, actor/owner association,
  available/active/completed/failed/abandoned states and validated transitions.
- Support prerequisites and requirements over quest state, inventory,
  statistics, reputation values/levels and world context.
- Support multiple simultaneous quests, ordered steps, objectives, progress,
  optional branching and configurable sequential/independent objective rules.
- Provide objective/progress operations for item collection, entity defeat,
  interaction, dialogue, location, container, quest-state and reputation goals.
- Provide explicit activation, progress, step completion, completion, failure
  and abandonment operations with typed lifecycle notifications.
- Provide extensible, idempotent reward handlers, initially items, currency,
  statistics and reputation.
- Support runtime-created quests, steps and objectives owned by the runtime
  instance. Never mutate immutable asset definitions or the shared asset
  registry.
- Serialize and restore all mutable state and runtime-created content.

Quest state must be observable without the event interpreter. Duplicate
progress/notification delivery must not duplicate completion or rewards. Use
existing public APIs and avoid circular dependencies.

## Tests and completion

Test multiple concurrent instances, prerequisites, reputation requirements,
objective progress, branching, state transitions, reward idempotency,
runtime-created content and save/restore. Update architecture, API and
data-format documentation to match the implementation.
