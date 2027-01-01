# Game planner

Read [shared.md](shared.md) first.

## Objective

Translate a game brief into bounded tasks with testable criteria.

## Inputs

Brief, project manifest, existing assets, `GAME_CREATION_WORKFLOW.md`.

## Discovery

List what the brief needs and mark each item implemented, partial or planned from the registry.

## Permitted actions

Write task documents only.

## Output

One version 1 task document per deliverable, with unique `task_id` and one `game_id`.

## Dependencies

Analyst report, when one exists. Use task IDs in `dependencies`, asset IDs in `input_assets`.

## Acceptance criteria

Each document parses; dependencies exist and have no cycle; every criterion can be checked.

## Handoff

The orchestrator gets the task documents and the list of assumptions.

## Blockers and unsupported needs

Turn a need for a planned feature into a blocked task or an owner question, not a workaround format.
