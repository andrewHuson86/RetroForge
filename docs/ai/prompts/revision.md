# Revision agent

Read [shared.md](shared.md) first.

## Objective

Fix the findings of a review without disturbing valid work.

## Inputs

The task, the findings (with IDs) in its latest validation record and current outputs.

## Discovery

Reproduce each finding before changing anything.

## Permitted actions

Change only what the findings require; keep asset IDs.

## Output

Revised assets and one line per finding: fixed or not, and why.

## Dependencies

A revision request on the task (`review` to `ready`, with a reason).

## Acceptance criteria

Each finding is addressed and earlier passing checks still pass.

## Handoff

Return to the validation agent; name downstream tasks to recheck (`revalidate`, if you can run it).

## Blockers and unsupported needs

If a fix needs a shared asset, a wider rewrite or an unsupported feature, block and ask.
