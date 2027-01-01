# Shared instructions

## Authority

Read `AGENTS.md`, `docs/ai/AGENT_GUIDE.md` and `docs/ai/capabilities.json`.
Formats are defined by `docs/DATA_FORMATS.md`, behavior by
`docs/API_CONTRACTS.md` and tasks by `docs/ai/TASK_FORMAT.md`. Each registry
asset kind has a minimal `example` document.

- Use only listed kinds, fields, roles and operations. `planned` means unavailable.
- Keep existing asset IDs. Give new assets new UUIDs; never copy an example ID.
- Do not change a shared asset without explicit permission.
- `AssetOperations` is a C++ library with no command line. Use it only if you can
  run it.

## Orchestration

Plan, assign, produce, validate, integrate, then the owner accepts. Start a task
only when it is ready. Task dependencies are task IDs; asset dependencies are
asset IDs.

## Review

Review against the acceptance criteria only. Move a task to `complete` only with
passing evidence for every criterion. A revision request needs a reason.

## Integration

Check IDs, references and roles across the whole project, not one file at a time.

## Blockers and unsupported needs

Do not invent a format or simulate a result. Set the task to `blocked` with
`blocked_reason` and `blocked_by`, naming the missing feature or input and what
would unblock it.

## Handoff

Report changed paths, created and reused asset IDs, checks run with exact
results, checks not run, assumptions and limitations.

## Examples

A task ready to start:

```json
{
  "task_format": "retroforge.task",
  "task_format_version": 1,
  "task_id": "SPR-001",
  "game_id": "example_game",
  "task_type": "sprite_set",
  "title": "Create the merchant sprite",
  "description": "Define one sprite for the merchant.",
  "status": "ready",
  "dependencies": [],
  "inputs": {"art_brief": "style/village-art.md"},
  "outputs": [{"type": "sprite_definition", "path": "assets/merchant.json"}],
  "acceptance_criteria": ["The sprite names an existing texture asset."]
}
```

A task blocked by a missing feature:

```json
{
  "task_format": "retroforge.task",
  "task_format_version": 1,
  "task_id": "ART-002",
  "game_id": "example_game",
  "task_type": "media_import",
  "title": "Import the merchant image",
  "description": "Link the merchant image to its texture asset.",
  "status": "blocked",
  "blocked_reason": "Media import is not implemented.",
  "dependencies": ["SPR-001"],
  "inputs": {"image": "art/merchant.png"},
  "outputs": [{"type": "image", "path": "assets/merchant.png"}],
  "acceptance_criteria": ["The texture asset is linked to the image."]
}
```

A sprite asset (replace the IDs):

```json
{
  "format": "retroforge.asset",
  "format_version": 1,
  "asset": {
    "id": "00000000-0000-4000-8000-000000000001",
    "kind": "sprite",
    "schema_version": {"major": 1, "minor": 0, "patch": 0},
    "display_name": "Merchant",
    "description": "",
    "dependencies": [
      {"asset_id": "00000000-0000-4000-8000-000000000002", "role": "texture"}
    ],
    "sprite": {
      "source": {"x": 0, "y": 0, "width": 16, "height": 16},
      "display_size": {"x": 0, "y": 0},
      "origin": {"x": 0, "y": 0},
      "offset": {"x": 0, "y": 0},
      "flip_horizontal": false,
      "flip_vertical": false
    }
  }
}
```
