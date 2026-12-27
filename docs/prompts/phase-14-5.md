# Phase 14.5 — Trigger system

Read the Phase 14 requirements and completed event-model/interpreter contracts.
Inspect typed notifications exposed by reputation, quests, interactions,
containers and world systems.

## Scope

Implement trigger registration, matching, lifecycle, persistence and dispatch.

Support area entry/exit, interaction, item collection/use, container opening,
entity defeat, location reached, timer expiry, map load, game startup, event
completion, variable changes, reputation value/level/threshold transitions,
quest availability/activation/step-or-objective completion/completion/failure/
abandonment.

Support actor/source filters, conditions, one-shot/repeatable semantics,
enable/disable/removal, runtime-created triggers and triggers owned by
runtime-created quests or steps. Matching triggers dispatch referenced events
through the interpreter. Trigger code consumes typed notifications and does
not own or mutate quest/reputation state.

## Tests and completion

Test each trigger family, source/actor filtering, conditions, one-shot and
repeatable behaviour, deterministic dispatch, runtime-created quest triggers
and save/restore of persistent trigger state. Avoid direct dependencies on
concrete gameplay classes where notification contracts suffice.

The Phase 13 review deferred `TileData::interaction` to this step: decide how a
tile interaction is matched and dispatched, and test it.
