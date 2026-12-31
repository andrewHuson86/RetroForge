# Documentation Task Log and Handoff

This file is the source of truth for the parallel documentation queue. Complete **one task per pass**. The owner reviews and merges each PR before the next task begins.

## Queue

| ID | Task | Status | Notes |
|---|---|---|---|
| DOC-000 | Workstream handoff foundation | merged | Merged in PR #67. |
| DOC-001 | Shared-core guide | merged | Merged in PR #68. |
| DOC-002 | Engine-core subsystem map | merged | Merged in PR #69. |
| DOC-003 | Unit-test index | merged | Merged in PR #70. |
| DOC-004 | Sample asset catalog | merged | Merged in PR #75. |
| DOC-005 | Runtime launcher guide | awaiting-review | Documents the implemented launcher, demo flow, asset-copy behavior, and limitations; awaiting owner review in PR #76. |
| DOC-006 | Editor framework guide | pending | Document only the existing framework foundation. |
| DOC-007 | Future-area proposals | pending | Propose boundaries for dialogue, audio, project manager, packaging, and demo games. |

Allowed statuses: `pending`, `in-progress`, `awaiting-review`, `merged`, or `blocked`.

## Current handoff

- **Current task:** DOC-005 — Runtime launcher guide
- **Branch:** `docs/runtime-launcher-guide`
- **Pull request:** https://github.com/andrewHuson86/RetroForge/pull/76
- **Files changed:** `docs/ai/docs/runtime-launcher-guide.md`, `docs/ai/docs/README.md`, `docs/ai/docs/documentation-task-log.md`
- **Evidence reviewed:** `runtime/game_launcher/src/main.cpp`; `runtime/game_launcher/CMakeLists.txt`; root `CMakeLists.txt`; `runtime/game_launcher/assets/demo_ui.json`; launcher-referenced `demo_sprite.png` and `demo_sheet.png` paths; `docs/TESTING_GUIDE.md`; `docs/DATA_FORMATS.md`; `tests/unit/CMakeLists.txt` and the existing unit-test index.
- **Validation:** Confirmed the target is `retroforge_runtime`, links Core and Engine, and copies the runtime asset directory beside the executable on each build. Checked the launcher's actual startup, in-memory definition/registry construction, input and UI flows, optional audio path, loop, and shutdown against source. Cross-checked launch and smoke-test instructions against the Testing Guide. No launcher-specific unit-test executable is documented/registered; the interactive app remains a manual smoke test. Confirmed the branch was created from `main`; the PR reports only three changed files, all under `docs/ai/docs/`. No engine build or tests were run.
- **Unresolved questions:** None for the documented current behavior. The launcher has no dedicated unit-test target; Windows desktop runtime validation remains an owner-side smoke test.
- **Next task:** DOC-006 — Editor framework guide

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
