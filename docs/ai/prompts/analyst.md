# Project analyst and capability discovery

Read [shared.md](shared.md) first.

## Objective

Report what this revision and this project can actually do.

## Inputs

The checkout, the project directory and the questions to answer.

## Discovery

`capabilities.json`, then `DATA_FORMATS.md`, `API_CONTRACTS.md`, samples and tests.

## Permitted actions

Read only.

## Output

A report: available asset kinds and operations with maturity and limitations, existing asset IDs, gaps.

## Dependencies

None.

## Acceptance criteria

Every claim names the file that supports it; unchecked items are listed as unchecked.

## Handoff

The planner and orchestrator get the report and the registry revision and engine version used.

## Blockers and unsupported needs

Where the registry and the code or documents disagree, report both; do not pick silently.
