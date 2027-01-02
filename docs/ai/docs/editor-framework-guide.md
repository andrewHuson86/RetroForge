# Editor Framework and Application Guide

## Scope and maturity

The editor is now a **partial, implemented desktop application and supporting C++ framework**, introduced across Phase 19. It can open a project, discover and inspect asset definitions, edit common metadata, save changes, undo/redo, show project diagnostics, and preview texture images, sprites and animations.

It is not yet a complete asset-authoring environment or production pipeline. The application inspector currently edits only `display_name` and `description`; media import is PNG only, media export is unsupported and the application imports PNG textures and removes assets; sprite previews show layout rather than actual texture pixels; and agent task orchestration is a library API rather than an integrated application workflow. The capability registry at [`docs/ai/capabilities.json`](../capabilities.json) is the concise machine-readable maturity reference.

## Build targets and dependencies

The root [CMakeLists.txt](../../../CMakeLists.txt) includes both editor targets:

- [`editors/framework`](../../../editors/framework/CMakeLists.txt) builds the static library `retroforge_editor_framework`, aliased as `RetroForge::EditorFramework`. It exposes `editors/framework/include`, requires C++20, and links publicly to `RetroForge::Core`.
- [`editors/app`](../../../editors/app/CMakeLists.txt) builds the `retroforge_editor` desktop executable. It links `RetroForge::EditorFramework`, `RetroForge::Engine`, and a local Dear ImGui library. The app uses SDL3 and Dear ImGui's docking branch.

The framework's public headers are under `editors/framework/include/retroforge/editor/`. The app entry point and panel composition are in [`editors/app/src/main.cpp`](../../../editors/app/src/main.cpp); reusable app-side ImGui helpers are in [`editors/app/src/widgets.hpp`](../../../editors/app/src/widgets.hpp).

## Project format and discovery

A project folder contains `retroforge.project.json`. The current version-1 project document has one required field, `name`. Asset discovery scans below the project directory for JSON documents with the `retroforge.asset` format marker; project opening loads the asset documents through their shared-core codecs.

The sample project manifest is [`samples/retroforge.project.json`](../../../samples/retroforge.project.json). The project file is not a complete project-settings, build-target, media-registry, or package manifest. Project opening and asset discovery do not imply that binary media is imported or resolved.

## Framework services

### Project and asset documents

[`project.hpp`](../../../editors/framework/include/retroforge/editor/project.hpp) defines `Project` and `AssetEntry`.

- `Project::open(root)` opens a project folder and loads asset documents. An unusable project file fails the open; asset-load problems are retained as issues.
- `assets()`, `find(id)`, and `filter(text)` expose loaded entries. Filters match asset name, kind, or relative path.
- `issues()` combines load problems with every engine validator's findings under the editor validation profile; the desktop Errors panel displays this result.
- `replace_text`, `with_field`, `add`, and `save` support validated in-memory edits and file writes. Save refuses to overwrite a file changed on disk since it was read.
- `decode_asset` selects a shared codec from the document's declared kind.

An `AssetEntry` keeps the current document text, last-saved text, decoded immutable definition, absolute path, and project-relative path. `dirty()` compares current and saved text.

### Session, history, and settings

[`session.hpp`](../../../editors/framework/include/retroforge/editor/session.hpp) provides the application-facing `Session`: open/close project, select an asset, edit metadata or an existing JSON value, undo/redo, save all, inspect dirty state, and access a log. A failed open leaves the current project open; a successful open discards the previous project's unsaved changes, so the caller should ask first.

[`history.hpp`](../../../editors/framework/include/retroforge/editor/history.hpp) provides bounded linear command history (default limit 200). Failed commands leave history unchanged.

[`settings.hpp`](../../../editors/framework/include/retroforge/editor/settings.hpp) loads and saves editor preferences: recent project paths (at most ten), UI scale, and panel visibility. A missing settings file gives defaults. The desktop app stores settings and ImGui layout in the platform preferences directory.

### Structured asset operations

[`asset_operations.hpp`](../../../editors/framework/include/retroforge/editor/asset_operations.hpp) exposes a display-free project asset service:

- Read an asset and its direct dependents.
- Query by kind, text, and direct dependency.
- Resolve required dependencies in load order.
- Validate the project or one asset using engine validators.
- Check a proposed document without writing.
- Create and update asset documents with validation and write-safety checks.

The library reports `export_media` as unsupported; `import_media` takes PNG textures and `remove` refuses assets that others depend on. Updates cannot change an asset's ID or kind. Writes that introduce new validation errors are rejected; missing references may remain as diagnostics for repair workflows. The application imports PNG textures and removes unused assets, both only with no unsaved changes; it cannot create other assets.

### Agent task graph

[`agent_tasks.hpp`](../../../editors/framework/include/retroforge/editor/agent_tasks.hpp) parses version-1 task documents and holds a game's task graph in memory. It checks task dependencies and status transitions, orders ready work, reports blockers, records acceptance evidence, traces asset producers/consumers, and identifies downstream tasks affected by changes.

Task dependencies are task IDs, distinct from asset IDs. The caller supplies task documents and available asset IDs. `TaskGraph` does not read or write task files, launch agents, call external models, or provide a persistent orchestration service. See the normative [task format and schema](../TASK_FORMAT.md).

### Validation and revision workflow

[`validation_workflow.hpp`](../../../editors/framework/include/retroforge/editor/validation_workflow.hpp) adds task-output validation and revision handling:

- `validate_task` reloads project assets and checks the task document, dependencies, declared outputs, and project validators.
- `validate_and_record` also appends the report to task history.
- `request_revision` returns a review task to ready when an error finding is attributed to that task.
- `complete_task` refuses failed reports and, by default, reports with checks that did not run.
- `revalidate` records reports for affected producing/downstream tasks in review or complete and lists other affected tasks as not run.

Custom validation kinds can be supplied by the caller. Media content checks are unavailable, and preview/runtime/game acceptance is not judged by this workflow. Reports use the version-1 `retroforge.validation_report` JSON format. See [AI validation guidance](../VALIDATION.md).

### Shared editor widgets

[`widgets.hpp`](../../../editors/framework/include/retroforge/editor/widgets.hpp) contains display-free helpers for asset choices, reference resolution, issue text, project-folder detection, JSON-pointer value access/replacement, color values, sprite layout, preview image lookup and sprite image regions. These helpers use project definitions and shared codecs; they do not own asset rules.

The app-side ImGui helpers in [`editors/app/src/widgets.hpp`](../../../editors/app/src/widgets.hpp) draw IDs, selections, references, and texture and sprite previews. Do not confuse these UI helpers with a full asset-kind-specific editor.

## Desktop application

The `retroforge_editor` application currently provides:

- Project-folder selection, open/recent/close, and save-all.
- An Assets browser filterable by name, kind, or path.
- An Inspector showing asset path, ID, kind, dependencies, and editable name/description.
- A Preview panel for sprite rectangles and animation frames. Animation timing uses the engine's `AnimationController`. Because texture assets do not yet identify image files, the sprite preview cannot display actual texture pixels.
- A Log panel and an Errors panel. Selecting a diagnostic with an asset ID selects that asset.
- Undo/redo, keyboard shortcuts, panel visibility, UI scale, and persisted layout/preferences.
- Unsaved-change confirmation before project close, switching, or quitting.

The app currently has no task-graph/agent orchestration UI, no general asset payload inspector, no dialogue/sequence/audio authoring panels, no media export, and no package/build workflow. These are not implied by the presence of corresponding data definitions or framework services.

## Test evidence

The editor framework and Phase 19 workflows are covered in the shared `retroforge_tests` executable configured by [`tests/unit/CMakeLists.txt`](../../../tests/unit/CMakeLists.txt):

- [`test_editor_framework.cpp`](../../../tests/unit/test_editor_framework.cpp): project opening, metadata edits, save, undo/redo, external-file conflict protection, load issues, failed-open behavior, and settings round-trips.
- [`test_asset_operations.cpp`](../../../tests/unit/test_asset_operations.cpp): reads, queries, dependency resolution, create/update, path and identity safety, validation rejection/repair, unsupported operations, and engine-validator coverage.
- [`test_agent_tasks.cpp`](../../../tests/unit/test_agent_tasks.cpp): schema/parser agreement, graph diagnostics/order, transitions, blockers, evidence, retry/revision rules, downstream impact, and tracing.
- [`test_validation_workflow.cpp`](../../../tests/unit/test_validation_workflow.cpp): passing/failed/incomplete checks, revision findings, history, and downstream revalidation.
- [`test_editor_widgets.cpp`](../../../tests/unit/test_editor_widgets.cpp): choices/references, numeric/enumeration/color values, invalid edits, animation playback, and diagnostic consistency.
- [`test_capability_registry.cpp`](../../../tests/unit/test_capability_registry.cpp): registry agreement with asset codecs, validators, dependency roles, diagnostic codes, and listed features.
- [`test_agent_prompts.cpp`](../../../tests/unit/test_agent_prompts.cpp): role-prompt completeness and parsing of embedded task/asset examples.

These tests exercise framework logic and integration without serving as a substitute for launching the desktop app. The editor executable itself has no dedicated unit-test source. Use the repository [Testing Guide](../../TESTING_GUIDE.md) and [Manual Tests](../../MANUALTESTS.md) for build and interactive verification.

## Boundaries and maintenance

- Keep project and asset-format details aligned with [Data Formats](../../../docs/DATA_FORMATS.md), [API Contracts](../../../docs/API_CONTRACTS.md), and the capability registry.
- Keep task schema and task-state rules aligned with [`TASK_FORMAT.md`](../TASK_FORMAT.md) and [`schemas/task.schema.json`](../schemas/task.schema.json).
- Keep validation report and workflow details aligned with [`VALIDATION.md`](../VALIDATION.md).
- Treat the capability registry's `partial` maturity and limitations as authoritative for editor completeness.
- When source or tests change, update this guide and the [Unit-Test Index](unit-test-index.md) through the documentation workstream. Do not update engine status, phase records, or canonical docs here.
