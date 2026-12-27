# Phase 14.4 — Event interpreter

Read the Phase 14 design and completed reputation, quest and event-model
contracts. Inspect existing interaction/container listeners and runtime
system ownership before implementation.

## Scope

Implement the runtime interpreter and registered action-handler mechanism.

- Sequential, conditional and delayed actions; variables, chaining,
  cancellation, completion notifications and structured errors.
- Extensible action registry. Event data must never execute arbitrary C++.
- Handlers for reputation changes and quest activation/progress/completion/
  failure/abandonment/rewards.
- Handlers to create runtime quests and add runtime steps/objectives.
- Handlers to create, enable, disable and remove runtime event/trigger
  definitions where supported by the data model.
- Existing world, inventory, statistics, movement, audio and presentation
  actions through owning systems' public APIs.
- Deterministic ordering and limits for action count, nesting/chaining depth
  and queued executions; cancellation and reentrancy protection.

Reputation and quest systems must not depend on this interpreter. Subscribe to
typed domain notifications and queue event work rather than recursively
executing arbitrary chains inside state-change callbacks.

## Tests and completion

Test ordered/branch/delayed execution, action-handler errors, cancellation,
quest/reputation actions, runtime quest/step creation, duplicate notification
safety and cycles such as reputation change → event → reputation change.
Ensure failures leave state valid and no rewards are duplicated.
