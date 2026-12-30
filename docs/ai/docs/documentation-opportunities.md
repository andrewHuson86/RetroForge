# Initial Documentation Opportunity Review

## Scope

This is a first-pass review of the repository on `main` after the Phase 19 AI
readiness foundation was merged. It identifies documentation that can be prepared
without changing the active engine task.

It is not a phase review, completion declaration, or replacement for the formal
architecture reviews required by the engine roadmap.

## Existing documentation baseline

The repository already has substantial technical documentation:

- `docs/ARCHITECTURE.md` describes the architecture and implementation decisions
  across the core and gameplay milestones.
- `docs/API_CONTRACTS.md` records many public C++ contracts, including core
  utilities, validation, rendering, resources, sprites, animation, movement,
  equipment, characters, quests, events, progression, effects, and camera behavior.
- `docs/DATA_FORMATS.md` describes the common asset envelope and implemented
  definition/runtime data formats, including sprites, animation, tiles, maps,
  items, equipment, characters, quests, progression, events, UI layouts, and menus.
- `docs/TESTING_GUIDE.md` and `docs/MANUALTESTS.md` describe build/test and selected
  interactive verification procedures.
- `docs/prompts/` contains milestone prompts from Phase 4.3 onward and review
  prompts for several completed phases.
- `docs/ai/` contains the initial agent workflow, asset-production, task-format,
  and validation guidance.

The main gap is not an absence of technical information. It is the lack of a
navigable guide that connects repository folders, subsystems, public contracts,
samples, and tests for a new developer or AI agent.

## First-pass review by phase group

| Phase area | Existing documentation evidence | Safe documentation opportunity |
|---|---|---|
| 0–3: foundation, shared core, serialization, validation | Architecture, API contracts, data formats, tests, and early milestone descriptions exist. | Create a shared-core guide explaining identifiers, Result/Error, filesystem, asset metadata, codecs, registry, dependency resolution, and validation as one coherent layer. |
| 4–6: window/rendering, resources, sprites, animation | API contracts, architecture, data formats, testing guide, manual tests, and source/tests exist. | Create a rendering/resource pipeline guide linking window lifecycle, logical rendering, resource loading, sprite definitions, texture dependencies, and animation playback. |
| 7–8: entities, components, collision, movement | Architecture and API contracts describe components, collision, movement, and modes; source and unit tests are present. | Create an entity/gameplay-runtime guide and document subsystem boundaries, update ownership, and the relationship between entities, components, movement, and collision. |
| 9–10: tiles, maps, map pieces, world | Architecture and data formats cover tiles, maps, map pieces, and world concepts. | Create a world-content guide that links tile, map, map-piece, world definitions, sample files, and dependency relationships. |
| 11–13: items, inventory, currency, equipment, characters, interactions, containers | Architecture, data formats, source, and tests cover many definitions and runtime systems. | Create a gameplay data guide distinguishing reusable definitions from runtime state and explaining how inventory, equipment, character, use, interaction, and container systems relate. |
| 14: reputation, quests, events, triggers, progression, skills, spells, effects, crafting | Architecture and data formats contain extensive material; API contracts cover many but not necessarily all subareas. | Create a progression-and-events guide with a dependency map and links to authoritative contracts. Treat crafting and the Phase 15 roadmap state cautiously; do not infer completion from the presence of code or docs. |
| 15: input, player assignment, camera, split-screen | Source and tests exist; architecture and API coverage is uneven across input, player assignment, and camera topics. The roadmap state is not marked complete in the current file. | Document only the observed current contracts and limitations. Do not describe the phase as complete or update its roadmap state. |
| 16: UI, inventory/equipment screens, standard menus | Architecture, data formats, API contracts, manual tests, source, and tests contain relevant information. | Create a UI subsystem guide showing layout definitions, runtime UI, menu behavior, inventory/equipment screens, current font/layout constraints, and manual test references. |

This table is a documentation map, not a statement that every milestone in each
range is complete. In particular, the current roadmap leaves the state of Phase
14.9 and Phase 15 blank, while `docs/STATUS.md` identifies the Phase 16 review as
the last completed task. This workstream must not reconcile or change that state.

## Existing folder documentation opportunities

### `shared/core`

This is a strong first target because it is the boundary between common engine
data/contracts and runtime implementation. A guide could map:
- Core types, identifiers, versions, Result/Error, math, and filesystem utilities.
- Asset metadata, definitions, codecs, registry, and dependency resolver.
- Validators and validation profiles.
- Definition types and their serializers.
- Tests that verify each contract.

The guide should link to `API_CONTRACTS.md` and `DATA_FORMATS.md`, not duplicate
their full specifications.

### `engine/core`

A subsystem map would help agents find the runtime implementation for animation,
camera, characters, collision, components, entities, inventory, items, maps,
movement, progression, quests, reputation, skills, spells, triggers, UI, and world
behavior. It should identify public headers versus implementation-only files and
link each subsystem to tests and API contracts.

Do not infer module independence solely from file names. Verify include and call
relationships before describing dependencies.

### `runtime/game_launcher`

A concise guide could explain the launcher target, entry point, demo asset loading,
runtime composition, and the current demonstration behavior. Keep it clear that
this is the current launcher/demo, not the future game project manager or packaged
game runtime.

### `editors/framework`

The current tree contains a small editor framework identity foundation. Document
only what is present. Explicitly distinguish it from the planned SDL3/ImGui editor
application, shared widgets, and individual editors.

### `tests/unit`

A test index can group tests by subsystem and identify which tests are headless,
which use SDL initialization, and which cover integration behavior. Verify those
claims from test code and CMake configuration.

### `samples`

A sample catalog can list each JSON sample, its asset kind, dependencies, and the
contract or behavior it demonstrates. Confirm each sample parses and matches the
current data-format documentation before describing it as valid.

## Future folder planning opportunities

These are proposed documentation topics only. Do not create empty directories or
source files.

| Future area | Candidate documentation | Boundary to preserve |
|---|---|---|
| Dialogue and cutscenes | Dialogue/cutscene data and runtime responsibility guide | Reuse event, character, UI, and asset contracts where appropriate; do not claim the current runtime supports the planned dialogue system. |
| Audio runtime and assets | Audio subsystem architecture proposal and asset/media conventions | Separate binary media, reusable audio definitions, runtime playback, synthesis, sequencing, and editor authoring. |
| Editor framework and individual editors | Editor module map and editor integration guide | Editors consume shared models and validation; they must not become a second implementation of engine rules. |
| Game project manager | Project manifest and project-directory proposal | Distinguish project-level configuration and asset discovery from individual asset definitions. |
| Builder and packaging | Build pipeline and package layout proposal | Distinguish development-time assets, converted runtime assets, and final distributable output. |
| Demonstration games | Sample/demo project conventions | Keep demonstrations as consumers of the engine, not sources of engine-only behavior. |

## Recommended order

1. Create a shared-core guide.
2. Create an engine-core subsystem map.
3. Create a test-suite index.
4. Create a sample asset catalog.
5. Create the current runtime and editor-framework guides.
6. Create future-area proposals for dialogue, audio, editors, project management,
   build/package, and demonstration games.

This order gives future agents the most useful navigation first and avoids
speculating about future systems before their implementation contracts exist.

## Evidence and limitations

The review used the current repository tree and existing architecture, API,
data-format, testing, manual-test, prompt, and AI-agent documentation. Individual
source and test files must be inspected before any detailed behavior claim is
written. This initial review is an opportunity list; it does not certify every
existing contract or sample.
