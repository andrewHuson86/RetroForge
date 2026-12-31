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
| DOC-005 | Runtime launcher guide | merged | Merged in PR #76. |
| DOC-006 | Editor framework guide | merged | Documents only the implemented minimal framework library and its foundation test; merged in PR #78. |
| DOC-007 | Future-area proposals | awaiting-review | Adds non-binding responsibility boundaries, dependencies, exclusions, open decisions, and a suggested dependency order for five future areas. |

Allowed statuses: `pending`, `in-progress`, `awaiting-review`, `merged`, or `blocked`.

## Current handoff

- **Current task:** DOC-006 — Editor framework guide
- **Branch:** `docs/editor-framework-guide`
- **Pull request:** https://github.com/andrewHuson86/RetroForge/pull/78
- **Files changed:** `docs/ai/docs/editor-framework-guide.md`, `docs/ai/docs/README.md`, `docs/ai/docs/documentation-task-log.md`
- **Evidence reviewed:** `editors/framework/CMakeLists.txt`; `editors/framework/include/retroforge/editor/framework_identity.hpp`; `editors/framework/src/framework_identity.cpp`; root `CMakeLists.txt`; `tests/unit/test_project_foundation.cpp`; `tests/unit/CMakeLists.txt`.
- **Validation:** Confirmed the static target `retroforge_editor_framework` and alias `RetroForge::EditorFramework`, its public include path, C++20 requirement, and public Core dependency. Verified the sole public function and returned identity string against its implementation. Confirmed the foundation test is part of `retroforge_tests` and links the editor framework; it does not establish editor UI or authoring behavior. Checked all new relative links against repository paths and confirmed PR #78 contains only three files, all under `docs/ai/docs/`. Branch was created from latest `main` (base SHA `8d4fefb9031a525ec23c54456dc6c7298d97f1a9`). No engine build or tests were run.
- **Unresolved questions:** None for the documented foundation. There is no implemented editor application, authoring workflow, or dedicated editor test suite in the inspected target.
- **Next task:** DOC-007 — Future-area proposals (begin only after PR #78 is merged).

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
