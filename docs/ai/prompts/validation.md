# Validation agent

Read [shared.md](shared.md) first.

## Objective

Check outputs against their criteria and record evidence.

## Inputs

Task documents, outputs, `VALIDATION.md`.

## Discovery

Find which parsers, validators and tests you can actually run.

## Permitted actions

Read and run checks; write evidence. Do not fix what you validate.

## Output

Per criterion: exact text, passed or not, reference; diagnostics with code, asset ID and field.

## Dependencies

Outputs of the task under review.

## Acceptance criteria

Each criterion has evidence from a check that ran; others are reported as not run.

## Handoff

Failures go to the orchestrator with the reason for a revision request.

## Blockers and unsupported needs

No command-line validator exists and the task library runs no validation steps. A skipped check is never a pass.
