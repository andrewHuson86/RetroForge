# Documentation Task Log and Handoff

This file is the source of truth for the parallel documentation queue. Complete **one task per pass**. The owner reviews and merges each PR before the next task begins.

## Queue

| ID | Task | Status | Notes |
|---|---|---|---|
| DOC-000 | Workstream handoff foundation | merged | Merged in PR #67. |
| DOC-001 | Shared-core guide | merged | Merged in PR #68. |
| DOC-002 | Engine-core subsystem map | merged | Merged in PR #69. |
| DOC-003 | Unit-test index | merged | Initial index merged in PR #70; expanded in this pass for Phase 19 editor and workflow tests. |
| DOC-004 | Sample asset catalog | merged | Merged in PR #75. |
| DOC-005 | Runtime launcher guide | merged | Merged in PR #76. |
| DOC-006 | Editor framework guide | merged | Initial guide merged in PR #78; substantially refreshed for Phase 19 in DOC-008. |
| DOC-007 | Future-area proposals | merged | Refreshed after Phase 18 and merged in PR #86; Phase 19 project/editor boundaries are refreshed in DOC-008. |
| DOC-008 | Phase 19 editor and workflow documentation refresh | awaiting-review | Refreshes the editor guide, unit-test index, opportunity audit, and future-area proposals for the partial editor/project/task/validation implementation. PR #95. |
| DOC-009 | AI production workflow integration guide | pending | Map how the capability registry, task schema, role prompts, task graph, and validation workflow fit together; distinguish implemented library services from caller-owned orchestration and remaining limitations. |

Allowed statuses: `pending`, `in-progress`, `awaiting-review`, `merged`, or `blocked`.

## Current handoff

- **Current task:** DOC-008 — Phase 19 editor and workflow documentation refresh
- **Branch:** `docs-phase19-editor-review`
- **Pull request:** https://github.com/andrewHuson86/RetroForge/pull/95
- **Files changed:** `docs/ai/docs/editor-framework-guide.md`, `docs/ai/docs/unit-test-index.md`, `docs/ai/docs/README.md`, `docs/ai/docs/documentation-opportunities.md`, `docs/ai/docs/future-area-proposals.md`, `docs/ai/docs/documentation-task-log.md`
- **Evidence reviewed:** `AGENTS.md`; `docs/ai/AGENT_GUIDE.md`; `docs/ai/CAPABILITIES.md`; `docs/ai/capabilities.json`; `docs/ai/TASK_FORMAT.md`; `docs/ai/VALIDATION.md`; `docs/API_CONTRACTS.md`; `docs/DATA_FORMATS.md`; `docs/prompts/phase-19-review.md`; editor framework public headers and implementations for project, session, settings, history, asset operations, agent tasks, validation workflow, and widgets; desktop editor app source and CMake; `tests/unit/CMakeLists.txt`; and the seven Phase 19 editor/agent-workflow test sources.
- **Validation:** Confirmed the new guide's API and app claims against current public headers/implementations and the capability registry. Confirmed all seven test-index additions are explicitly registered in `tests/unit/CMakeLists.txt` and inspected their test cases. Checked repository paths and source names against current `main`. Compared the branch with the latest `main`; changes are limited to six files under `docs/ai/docs/`. Documentation-only; no engine build or tests were run.
- **Unresolved questions:** The editor capability remains partial. The task graph and validation workflow are library APIs with caller-owned task-file I/O; the desktop app does not expose agent orchestration. Media import/export, full payload authoring, actual texture previews, and general build/package workflows remain unimplemented. Adjacent wording in `docs/ai/AGENT_GUIDE.md` and the introductory report paragraph in `docs/ai/VALIDATION.md` need owner follow-up outside this workstream's permitted edit directory; the opportunity audit records the exact issues.
- **Next task:** DOC-009 — AI production workflow integration guide, after PR #95 is reviewed and merged.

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
