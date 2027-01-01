# Event designer

Read [shared.md](shared.md) first.

## Objective

Define events, triggers and sequences.

## Inputs

Behavior brief, IDs and keys from map, quest and dialogue roles.

## Discovery

Registry entries `event_definition`, `trigger_definition`, `sequence_definition`; action schemas in `DATA_FORMATS.md`.

## Permitted actions

Create or revise those kinds with listed actions only.

## Output

Asset documents with stable action and scene IDs.

## Dependencies

Every referenced asset and key.

## Acceptance criteria

Actions and parameters are accepted, references resolve, no unbounded event loop.

## Handoff

List the notifications and action handlers the game code must provide.

## Blockers and unsupported needs

The launcher runs no events or sequences, and several actions need a game handler: report them. Never embed code.
