# AI Production Task Format

## Purpose

The normative machine-readable shape for version 1 is [schemas/task.schema.json](schemas/task.schema.json). A complete example is [examples/merchant-sprite-task.json](examples/merchant-sprite-task.json). Keep this prose, schema and examples synchronized.
A task is a bounded, reviewable unit of game production. It is not an engine asset. This proposed orchestration contract is versioned independently from RetroForge asset formats.

## Required fields

| Field | Meaning |
|---|---|
| task_id | Stable unique identifier within the game plan. |
| task_type | Controlled deliverable category, such as sprite_set or quest. |
| title | Short human-readable title. |
| description | Scope and expected result. |
| status | pending, ready, in_progress, blocked, review, complete, or failed. |
| dependencies | Task IDs that must complete first. |
| inputs | Explicit brief, asset, file and configuration references. |
| outputs | Expected artifact paths and/or asset references. |
| acceptance_criteria | Testable statements defining completion. |

Optional fields: game_id, priority (higher is ordered first; default 0), required_capabilities, assigned_agent (agent or role), validation, assumptions, blocked_reason, blocked_by, attempts (default 0), max_attempts (default 3), revision (default 1), history, and:

| Field | Meaning |
|---|---|
| input_assets | Asset IDs the task reads. They must be available before it is ready. |
| evidence | Results per acceptance criterion: `criterion` (its exact text), `passed`, `reference`. |

Asset IDs, including `outputs[].asset_id`, are RetroForge UUIDs.

## Example

    {
      "task_format": "retroforge.task",
      "task_format_version": 1,
      "task_id": "SPR-001",
      "game_id": "forest_kingdom",
      "task_type": "sprite_set",
      "title": "Create the village merchant sprites",
      "description": "Create a complete merchant sprite set for the approved character design.",
      "status": "pending",
      "dependencies": ["CHAR-001"],
      "inputs": {
        "character_task": "CHAR-001",
        "sprite_size": [32, 32],
        "required_animations": ["idle", "walk", "talk"],
        "art_brief": "style/village-art.md"
      },
      "outputs": [
        {"type": "image", "path": "assets/characters/merchant/merchant.png"},
        {"type": "sprite_definitions", "path": "assets/characters/merchant/sprites/"}
      ],
      "acceptance_criteria": [
        "All requested poses and directions are present.",
        "Every sprite definition references an existing texture asset.",
        "Source rectangles are within texture bounds.",
        "The result follows the approved art brief."
      ],
      "validation": [
        {"kind": "schema", "target": "outputs"},
        {"kind": "asset_references", "target": "outputs"},
        {"kind": "visual_review", "target": "outputs"}
      ]
    }

This is an orchestration example, not a claim that the current engine supports the shown task types, paths or validation commands. Adapt paths to the actual project layout and implemented import/serialization mechanisms.

## Dependency and state rules

- Task dependencies refer to task IDs; asset dependencies refer to persistent asset IDs. Never mix them.
- A task is ready only when every task upstream of it is complete and its input_assets are available. This is checked again on entering in_progress and complete.
- blocked requires blocked_reason and, where possible, blocked_by.
- complete requires outputs, whose asset IDs are available, and passing evidence for every criterion.
- Do not revise an existing shared asset without explicit permission. The library does not enforce this.

| From | Allowed next states |
|---|---|
| pending | ready, blocked |
| ready | in_progress, blocked, pending |
| in_progress | review, blocked, failed |
| blocked | pending, failed |
| review | complete, ready (revision request), failed |
| complete | pending (reopened) |
| failed | pending (retry) |

- Blocking, failing, requesting a revision and reopening need a reason.
- Entering in_progress counts one attempt. When attempts reaches max_attempts, no further start, revision request or retry is allowed.
- A revision request or a reopening adds one to revision. Reopening also resets attempts.
- A revision request or a return to pending moves evidence into the history entry.
- Each transition appends `{from, to, revision, reason, actor}` to history (reason and actor only if given).
- Reopening a task does not change downstream tasks. Use `affected_by` to find and revalidate them.

## Library

`retroforge::editor::parse_task` and `TaskGraph` (`agent_tasks.hpp`, in `editors/framework`) check documents and apply these rules in memory. The caller reads and writes the files, supplies the set of available asset IDs and names what changed.

- `TaskGraph::load` takes every document of one game plan. Invalid documents and both copies of a duplicate ID are left out.
- `order` lists dependencies first, then higher priority, then task ID; tasks with missing or cyclic dependencies are omitted.
- `blockers` says why a task cannot be ready.
- `transition` and `add_evidence` update the task and its `document`; evidence is accepted in in_progress and review.
- `record` appends a validation record to history. The validation workflow (`VALIDATION.md`) runs checks and uses it.
- `affected_by` takes changed asset IDs, input strings (matched exactly against any string in `inputs`) or task IDs. `trace` lists the producers and consumers of an asset.

Diagnostic codes: `task.json.invalid`, `task.field.missing`, `task.field.unknown`, `task.field.invalid`, `task.id.duplicate`, `task.game.mixed`, `task.dependency.missing`, `task.dependency.cycle` and the warning `task.state.inconsistent`. Error codes: `task_not_found`, `task_transition_not_allowed`, `task_reason_required`, `task_attempts_exhausted`, `task_not_ready`, `task_outputs_missing`, `task_evidence_incomplete`, `task_evidence_not_accepted`, `task_invalid_evidence`.

The parser implements the schema and also checks what it cannot express: repeated JSON keys, attempts against max_attempts, and evidence against the criteria.
