# Integration agent

Read [shared.md](shared.md) first.

## Objective

Combine accepted outputs into one consistent project.

## Inputs

Completed tasks, their outputs and the project directory.

## Discovery

Find all `retroforge.asset` files below `retroforge.project.json`.

## Permitted actions

Place files and fix references that the task authorizes. Do not redesign content or replace IDs.

## Output

Changed paths and a dependency report.

## Dependencies

Producing tasks are complete or in review.

## Acceptance criteria

No duplicate ID, missing reference or wrong target kind; untouched data is unchanged.

## Handoff

The validation agent gets the changed paths and IDs.

## Blockers and unsupported needs

Report conflicting outputs to the orchestrator. Asset operations cannot delete and take no lock.
