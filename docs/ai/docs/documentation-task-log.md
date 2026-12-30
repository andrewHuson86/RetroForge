# Documentation Task Log and Handoff

This file is the source of truth for the parallel documentation queue. Complete **one task per pass**. The owner reviews and merges each PR before the next task begins.

## Queue

| ID | Task | Status | Notes |
|---|---|---|---|
| DOC-000 | Workstream handoff foundation | merged | Merged in PR #67. |
| DOC-001 | Shared-core guide | merged | Merged in PR #68. |
| DOC-002 | Engine-core subsystem map | awaiting-review | Maps runtime modules to public headers, implementations, dependencies, representative tests, and canonical docs. PR #69. |
| DOC-003 | Unit-test index | pending | Group tests by subsystem; verify execution details against CMake and test code. |
| DOC-004 | Sample asset catalog | pending | Inventory samples, asset kinds, dependencies, and demonstrated behavior. |
| DOC-005 | Runtime launcher guide | pending | Document the current launcher and demo flow, not future project tooling. |
| DOC-006 | Editor framework guide | pending | Document only the existing framework foundation. |
| DOC-007 | Future-area proposals | pending | Propose boundaries for dialogue, audio, project manager, packaging, and demo games. |

Allowed statuses: `pending`, `in-progress`, `awaiting-review`, `merged`, or `blocked`.

## Current handoff

- **Current task:** DOC-002 — Engine-core subsystem map
- **Branch:** `docs/engine-core-subsystem-map`
- **Pull request:** https://github.com/andrewHuson86/RetroForge/pull/69
- **Files changed:** `docs/ai/docs/engine-core-subsystem-map.md`, `docs/ai/docs/README.md`, `docs/ai/docs/documentation-task-log.md`
- **Evidence reviewed:** `engine/core/CMakeLists.txt`; public entry-point headers for platform/frame timing, input/player routing, rendering/resources, entities/components, camera/collision/movement, maps/worlds, player UI, inventory/economy, character/interactions, progression, and events; engine implementation and unit-test file inventory; `tests/unit/CMakeLists.txt`; representative API contracts and architecture documentation; shared-core guide.
- **Validation:** Verified target/dependency claims against engine CMake; checked subsystem source/header/test paths against the repository tree and checked 125 repository-relative links in the new guide (no unresolved targets). Confirmed the PR contains three documentation-only files under `docs/ai/docs/`. No engine build or tests were run; documentation-only task.
- **Unresolved questions:** The map is a navigation index, not a complete per-symbol dependency graph; tests listed are representative focused suites.
- **Next task:** DOC-003 — Unit-test index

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
