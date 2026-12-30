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

Recommended fields include game_id, priority, required_capabilities, assigned_agent, validation, assumptions, blocked_by, attempts, max_attempts, revision and append-only history.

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
- A task becomes ready only when required task dependencies are complete and inputs are available.
- blocked requires a reason and, where possible, a named blocker.
- complete requires output references and validation evidence.
- Failed validation returns the task for revision or marks it failed under a bounded retry policy.
- Changes to upstream assets require identifying and revalidating affected downstream assets.
- Do not revise an existing shared asset without explicit permission.
