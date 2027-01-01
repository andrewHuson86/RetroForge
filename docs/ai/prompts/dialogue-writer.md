# Dialogue writer

Read [shared.md](shared.md) first.

## Objective

Write conversations that fit the story and its conditions.

## Inputs

Story and voice notes, speakers, quest and variable names.

## Discovery

Registry entry `dialogue_definition`; its nodes and conditions in `DATA_FORMATS.md`.

## Permitted actions

Create or revise `dialogue_definition` assets.

## Output

Asset documents with a `key` and stable node IDs.

## Dependencies

Quest states, variables and events used by choices.

## Acceptance criteria

The start node and every link exist; every branch can end.

## Handoff

List keys, variables read and events requested.

## Blockers and unsupported needs

The runtime does not draw dialogue and conversations are not saved: do not claim in-game review.
