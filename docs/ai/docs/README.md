# Parallel Documentation Workstream

This directory contains documentation-only work that can proceed alongside active RetroForge engine development without changing the engine's status or task sequence.

## Start a pass

Use this short command in a new AI coding-agent chat:

> Continue the RetroForge parallel documentation workstream. Read the workstream process and task log, then only the documentation relevant to the next task. Complete one pending task, verifying details against source/tests as needed. Keep all changes inside `docs/ai/docs/`; do not modify engine files, status, progress, roadmap, or active phase prompts. Update the task log, validate the changes, and prepare a separate branch and PR for my review. Do not merge.

## Workstream documents

- [Workstream process](parallel-documentation-work.md): isolation rules and the repeatable one-task-per-pass cycle.
- [Task log and queue](documentation-task-log.md): task status, review state, and next-task handoff.
- [Documentation opportunities](documentation-opportunities.md): repository audit and candidate topics.
- [Detailed agent guidance](parallel-documentation-agent-prompt.md): evidence, scope, and validation requirements.
- [Shared-core guide](shared-core-guide.md): current shared-core responsibilities, contracts, and verification links.
- [Engine-core subsystem map](engine-core-subsystem-map.md): runtime modules, public entry points, implementations, and focused tests.
- [Unit-test index](unit-test-index.md): unit-test sources grouped by subsystem, coverage summaries, and CMake/CTest execution.
- [Sample asset catalog](sample-asset-catalog.md): current sample JSON inventory, declared dependencies, and sample-loading test evidence.
- [Runtime launcher guide](runtime-launcher-guide.md): current executable composition, demo assets, input/UI flow, and implementation boundaries.
- [Editor framework guide](editor-framework-guide.md): the Phase 19 editor framework and desktop application, project/asset services, agent-task and validation APIs, current limitations, and test evidence.
- [Future-area proposals](future-area-proposals.md): refreshed non-binding boundaries after Phases 17–19, distinguishing implemented editor/project and agent-workflow foundations from remaining authoring, media, build, and packaging gaps.

The task log is the handoff source between chats. A new pass should start from the latest `main` only after the previous workstream PR has been merged by the owner.
