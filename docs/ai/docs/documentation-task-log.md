# Documentation Task Log and Handoff

This file is the source of truth for the parallel documentation queue. Complete **one task per pass**. The owner reviews and merges each PR before the next task begins.

## Queue

| ID | Task | Status | Notes |
|---|---|---|---|
| DOC-000 | Workstream handoff foundation | merged | Merged in PR #67. |
| DOC-001 | Shared-core guide | merged | Merged in PR #68. |
| DOC-002 | Engine-core subsystem map | merged | Merged in PR #69. |
| DOC-003 | Unit-test index | merged | Merged in PR #70. |
| DOC-004 | Sample asset catalog | awaiting-review | Adds a 19-file inventory with declared dependencies and test evidence; awaiting owner review in PR #75. |
| DOC-005 | Runtime launcher guide | pending | Document the current launcher and demo flow, not future project tooling. |
| DOC-006 | Editor framework guide | pending | Document only the existing framework foundation. |
| DOC-007 | Future-area proposals | pending | Propose boundaries for dialogue, audio, project manager, packaging, and demo games. |

Allowed statuses: `pending`, `in-progress`, `awaiting-review`, `merged`, or `blocked`.

## Current handoff

- **Current task:** DOC-004 — Sample asset catalog
- **Branch:** `docs/sample-asset-catalog`
- **Pull request:** https://github.com/andrewHuson86/RetroForge/pull/75
- **Files changed:** `docs/ai/docs/sample-asset-catalog.md`, `docs/ai/docs/README.md`, `docs/ai/docs/documentation-task-log.md`
- **Evidence reviewed:** All 19 JSON files under `samples/`; common asset-envelope implementation in `shared/core/src/json_asset_definition_codec.cpp`; character, equipment, map, tile, and map-piece definitions/codecs; sample-loading tests in `tests/unit/test_tile_definition.cpp`, `test_map.cpp`, `test_equipment.cpp`, and `test_character.cpp`; map-piece fixture coverage in `test_map_piece_definition.cpp`; relevant sections of `docs/DATA_FORMATS.md`.
- **Validation:** Inventory and dependency descriptions checked against the actual JSON documents. Test claims checked against the named Catch2 cases. Explicitly distinguished the map-piece fixture test from loading the sample file, and noted that the texture sample is metadata only (no image file). Validated all 27 relative Markdown links against the repository tree (including the samples directory link); all resolve. Compared the branch with main and confirmed the only three changed files are under docs/ai/docs/. No engine build or tests were run. No engine build or tests run.
- **Unresolved questions:** The current sample set does not include a media image for the texture metadata. The map-piece sample is catalogued but is not loaded by the current map-piece unit test.
- **Next task:** DOC-005 — Runtime launcher guide

## Pass completion rules

When starting a task, mark it `in-progress` in your task branch.

When the work is complete and a PR is opened, change it to `awaiting-review` and fill in the handoff fields below. Do not mark it `merged` yourself unless GitHub confirms that the previous PR was merged. The next pass must check the recorded PR state before doing new work.

If the previous PR is still open, stop and report that owner review is pending. If it was closed without merging, mark the task `blocked` and ask the owner how to proceed. If it was merged, mark it `merged`, then select the first remaining `pending` task.

## Handoff template

Replace the current handoff fields when a pass is completed:

- **Current task:** DOC-### — short title
- **Branch:** `branch-name`
- **Pull request:** URL
- **Files changed:** List paths
- **Evidence reviewed:** Source, tests, samples, and docs inspected
- **Validation:** Exact checks performed and results
- **Unresolved questions:** None, or list them
- **Next task:** DOC-### — short title

Keep prior task outcomes in the queue table. Do not update engineering status, progress, roadmap, or phase records.
