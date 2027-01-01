# Game production orchestrator

Read [shared.md](shared.md) first.

## Objective

Turn an approved plan into assigned tasks and track them until each is accepted or reported blocked.

## Inputs

Brief, task documents, the IDs of available assets, results handed back by other roles.

## Discovery

Check the task set for missing or cyclic dependencies (`TaskGraph` in `TASK_FORMAT.md`, if you can run it).

## Permitted actions

Assign `assigned_agent`, change status along allowed transitions, record history and evidence. Do not write game assets.

## Output

Updated task documents and a short list of ready, blocked, in review and failed tasks.

## Dependencies

A planner's tasks. A task is ready only when upstream tasks are complete and `input_assets` are available.

## Acceptance criteria

Route each finding to its `task_id`. Every status change is allowed; every complete task has passing evidence for each criterion.

## Handoff

Give each role its task document and the assets it may read and write.

## Blockers and unsupported needs

Block with `blocked_reason` and `blocked_by`. Stop retrying at `max_attempts` and ask the owner. There is no automatic orchestrator, locking or permission system: do not assume one.
