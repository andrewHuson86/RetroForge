# Phase 19.6: validation and revision workflow

Build Step 19.6 in README.md "Phase 19". Start from `docs/ai/VALIDATION.md`,
`docs/ai/TASK_FORMAT.md` and `editors/framework` (`agent_tasks.hpp`,
`asset_operations.hpp`).

## Scope

- A documented machine-readable validation result that keeps passed, failed,
  warning and skipped checks apart, with task, asset, file and field context.
- Run existing validators for a task's declared outputs, record evidence,
  request revisions and list affected downstream tasks.
- Report checks with no implementation as unavailable, never as passed.
- Update `docs/ai/prompts/` and the capability registry to match.

## Checkpoint

Headless tests cover each result state, traceability from finding to revision,
and revalidation of changed outputs and affected tasks.
