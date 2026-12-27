# Phase 14.1 — Reputation system

Read the Phase 14 requirements in `README.md` and the corresponding
architecture, API and data-format contracts. Inspect existing identifier,
asset, validation, serialization and character/runtime-state conventions.

## Scope

Implement the reputation system only. It must not depend on quests or events.

- Define reusable, validated reputation definitions for faction, organization
  or individual targets, with stable IDs, descriptions, defaults, inclusive
  bounds and configurable named levels/thresholds.
- Implement independent actor-to-target runtime values with set, increase,
  decrease, reset and read-only query operations.
- Clamp valid changes to configured bounds. Invalid references and malformed
  definitions fail safely without partial mutation.
- Resolve levels deterministically. Distinguish raw value changes, level
  transitions and threshold crossings. No-op operations emit no change event.
- Publish typed domain notifications with actor/target IDs and before/after
  values and levels through an engine-owned notification contract.
- Serialize and restore runtime values separately from immutable definitions.

Follow existing C++20, Result/Error, ownership, validation and test conventions.
Do not add global mutable state or make reputation call the event interpreter.
Keep notification payloads independent of concrete subscribers.

## Tests and completion

Test multiple actors/targets, bounds, exact threshold edges, level transitions,
no-op changes, invalid references, notification payloads and save/restore.
Run available Debug and Release tests. Update architecture, API and data-format
documentation to match the implementation.
