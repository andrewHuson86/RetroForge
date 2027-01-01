# Phase 19.4: AI agent task and dependency framework

Build Step 19.4 in README.md "Phase 19". Start from `docs/ai/TASK_FORMAT.md`
and `docs/ai/schemas/task.schema.json`.

## Scope

- Deterministic parsing and validation of versioned task documents.
- Task dependencies, readiness, blocked reasons, ordering and allowed state
  transitions, kept separate from asset dependencies.
- Traceable inputs, outputs (asset IDs), acceptance criteria and evidence, and
  detection of downstream tasks affected by changed inputs.
- No autonomous orchestrator. Update `docs/ai/capabilities.json`.

## Checkpoint

Task documents validate against the schema; invalid, missing and cyclic
dependencies are reported; transitions are documented and tested; existing
examples conform.
