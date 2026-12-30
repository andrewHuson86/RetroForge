# Documentation Task Log and Handoff

This file is the source of truth for the parallel documentation queue. Complete **one task per pass**. The owner reviews and merges each PR before the next task begins.

## Queue

| ID | Task | Status | Notes |
|---|---|---|---|
| DOC-000 | Workstream handoff foundation | awaiting-review | Establishes the repeatable queue and review cycle. PR #67. |
| DOC-001 | Shared-core guide | pending | First documentation deliverable. Map current `shared/core` responsibilities, contracts, serialization/validation, and relevant tests. |
| DOC-002 | Engine-core subsystem map | pending | Link modules to public headers, implementation, dependencies, tests, and canonical docs. |
| DOC-003 | Unit-test index | pending | Group tests by subsystem; verify execution details against CMake and test code. |
| DOC-004 | Sample asset catalog | pending | Inventory samples, asset kinds, dependencies, and demonstrated behavior. |
| DOC-005 | Runtime launcher guide | pending | Document the current launcher and demo flow, not future project tooling. |
| DOC-006 | Editor framework guide | pending | Document only the existing framework foundation. |
| DOC-007 | Future-area proposals | pending | Propose boundaries for dialogue, audio, project manager, packaging, and demo games. |

Allowed statuses: `pending`, `in-progress`, `awaiting-review`, `merged`, or `blocked`.

## Current handoff

- **Current task:** DOC-000 — Workstream handoff foundation
- **Branch:** `ai-parallel-documentation-handoff`
- **Pull request:** https://github.com/andrewHuson86/RetroForge/pull/67
- **Files changed:** `README.md`, `documentation-opportunities.md`, `documentation-task-log.md`, `parallel-documentation-agent-prompt.md`, `parallel-documentation-work.md` (all under `docs/ai/docs/`)
- **Evidence reviewed:** Existing workstream instructions, initial opportunity audit, and branch/PR history.
- **Validation:** Compared against `main`; five added documentation files and no engine/protected-file changes. No engine build or tests were run.
- **Unresolved questions:** None.
- **Next task:** DOC-001 — Shared-core guide

## Pass completion rules

When starting a task, mark it `in-progress` in your task branch.

When the work is complete and a PR is opened, change it to `awaiting-review` and fill in the handoff fields below. Do not mark it `merged` yourself unless GitHub confirms that the previous PR was merged. The next pass must check the recorded PR state before doing new work.

If the previous PR is still open, stop and report that owner review is pending. If it was closed without merging, mark the task `blocked` and ask the owner how to proceed. If it was merged, mark it `merged`, then select the first remaining `pending` task.

## Handoff template

Replace the current handoff fields when a pass is completed:

- **Current task:** DOC-###
- **Branch:** `branch-name`
- **Pull request:** URL
- **Files changed:** List paths
- **Evidence reviewed:** Source, tests, samples, and docs inspected
- **Validation:** Exact checks performed and results
- **Unresolved questions:** None, or list them
- **Next task:** DOC-### — short title

Keep prior task outcomes in the queue table. Do not update engineering status, progress, roadmap, or phase records.
