# Initial Documentation Opportunity Review

## Scope

This is a first-pass review of the repository documentation opportunities. It is not a phase review, completion declaration, or replacement for formal architecture reviews.

The task queue and pass-to-pass status are maintained in [documentation-task-log.md](documentation-task-log.md). This file describes the candidate scope; the task log determines what should be done next.

## Existing documentation baseline

The repository already has substantial technical documentation:

- `docs/ARCHITECTURE.md` describes architecture and implementation decisions across core and gameplay milestones.
- `docs/API_CONTRACTS.md` records public C++ contracts for many core and gameplay systems.
- `docs/DATA_FORMATS.md` describes the common asset envelope and data formats.
- `docs/TESTING_GUIDE.md` and `docs/MANUALTESTS.md` describe testing and selected interactive verification.
- `docs/prompts/` contains milestone prompts and review prompts.
- `docs/ai/` contains agent workflow, asset-production, task-format, and validation guidance.

The main opportunity is improving navigation between repository folders, subsystems, public contracts, samples, and tests, rather than duplicating the existing specifications.

## Candidate documentation tasks

The task log controls priority and status. Each item below should be handled as a separate, independently reviewable pass.

| Candidate | Documentation deliverable | Evidence needed |
|---|---|---|
| Shared core | Guide to `shared/core` responsibilities, public contracts, serialization, validation, and tests. | Public headers, implementation, relevant unit tests, API/data docs. |
| Engine core | Subsystem map linking `engine/core` modules to public headers, implementation, dependencies, tests, and contracts. | Source tree, include/call relationships, tests, API contracts. |
| Unit tests | Test-suite index grouped by subsystem, with execution expectations. | Test sources and CMake configuration. |
| Samples | Catalog of sample assets, kinds, dependencies, and demonstrated behavior. | Sample files, parsers/validators, data-format docs. |
| Runtime launcher | Guide to the current launcher entry point, composition, and demo asset flow. | Launcher source, target configuration, samples. |
| Editor framework | Refresh the guide for the Phase 19 desktop app, project/session services, asset operations, task graph, validation workflow, widgets, and limitations. | Editor app/framework source, capability registry, task/validation contracts, focused tests, CMake. |
| Future areas | Reconcile proposals with Phase 19's partial project/editor/task/validation implementation; retain clear boundaries for unimplemented authoring, media, build, and packaging. | Current editor/project/task source, capability registry, API/data docs, focused tests. |

## Phase-group context

| Phase area | Existing documentation | Potential guide |
|---|---|---|
| 0–3: foundation/core/serialization/validation | Architecture, API contracts, data formats, tests. | Shared-core guide. |
| 4–6: rendering/resources/sprites/animation | API, architecture, data formats, testing, manual tests. | Rendering/resource pipeline guide. |
| 7–8: entities/components/collision/movement | Architecture, API contracts, source/tests. | Entity/gameplay-runtime guide. |
| 9–10: tiles/maps/world | Architecture and data formats. | World-content guide. |
| 11–13: items/inventory/equipment/characters/interactions/containers | Architecture, data formats, source/tests. | Gameplay-data guide distinguishing definitions from runtime state. |
| 14: progression/quests/events/skills/spells/effects/crafting | Architecture, data formats, partial API coverage. | Progression-and-events guide. |
| 15: input/player assignment/camera/split-screen | Source/tests; documentation coverage varies. | Document only verified contracts and limitations. |
| 16: UI and menus | Architecture, data formats, API, manual tests, source/tests. | UI subsystem guide. |
| 17–18: dialogue, sequences, and audio | Runtime definitions, runners, audio backend, gameplay integration, and focused tests; authoring/media pipelines remain partial or proposed. | Keep future-area boundaries aligned with implemented runtime contracts. |
| 19: editor and AI production workflow | Desktop editor, project discovery, asset operations, task graph, validation/revision workflow, capability registry, role prompts, and shared widgets. | Refresh the editor guide and test index; map implemented library services separately from app UI and remaining workflow gaps. |

This table does not declare every milestone complete. Do not infer completion from the presence of code or documentation, and do not resolve discrepancies in phase status in this workstream.

## Future folder planning

These are proposals only; do not create source directories or placeholder files.

- Dialogue/cutscenes: proposed data and runtime responsibilities; reuse event, character, UI, and asset contracts where appropriate.
- Audio: separate media assets, definitions, runtime playback, sequencing, synthesis, and editor authoring.
- Editors: consume shared models and validation rather than duplicating engine rules.
- Game project manager: distinguish project configuration and asset discovery from individual asset definitions.
- Builder/packaging: distinguish development assets, converted runtime assets, and distributable output.
- Demonstration games: remain consumers of the engine, not sources of engine-only behavior.

## Evidence limitation

This is an opportunity map, not a verification of every subsystem or sample. Each task must inspect its own relevant source, tests, and canonical documentation before making detailed claims.


## Post-Phase 19 review

The Phase 19 implementation changes the earlier editor-framework opportunity substantially. The framework is no longer only an identity library: it now has project/session/history/settings, structured asset operations, agent task graph, validation/revision workflow, and widget helpers, alongside a desktop editor executable. The editor is still partial: its visible inspector edits common metadata, previews are limited, and media import/export and several asset operations remain unsupported. The capability registry and focused tests are the starting evidence for any follow-up documentation; do not infer a complete authoring or orchestration workflow from the framework APIs.


### Related AI-guidance follow-up outside this workstream's edit boundary

The Phase 19 review also found two adjacent files under `docs/ai/` that should be reconciled by their owning documentation task, but they are outside this workstream's permitted `docs/ai/docs/` change boundary:

- `docs/ai/AGENT_GUIDE.md` still says not to assume an editor, renderer, or audio backend exists. The repository now has a desktop editor and implemented rendering/audio foundations; the guidance should instead direct agents to check the current capability registry and distinguish partial support from absence.
- `docs/ai/VALIDATION.md` still introduces the machine-readable report as a future proposal, although Phase 19 implements `ValidationReport::to_json` and documents its version-1 fields later in the same file. Clarify that the report exists and identify the fields still absent (including engine revision and a separate output-artifact inventory).

These files were inspected for context but intentionally not modified here.
