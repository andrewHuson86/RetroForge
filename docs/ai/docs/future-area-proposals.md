# Future-Area Architecture Proposals

## Status and intent

This document records non-binding proposals and remaining product/tooling gaps after the Phase 19 implementation. It is not an implementation specification, approved milestone sequence, or claim that the proposed applications and pipelines exist. Current source, public headers, tests, and canonical API/data-format documents take precedence.

The repository contains implemented dialogue/sequence runtime foundations (Phase 17), audio runtime and gameplay integration (Phase 18), and a partial desktop editor plus project/asset/task/validation framework (Phase 19). Do not describe these foundations as wholly future work. Remaining opportunities include deeper asset-kind authoring, dialogue/sequence/audio workflows, media import/export, persistent agent orchestration, richer project management, build/package workflows, and consumer examples.

Useful current references: [API contracts](../../../docs/API_CONTRACTS.md), [data formats](../../../docs/DATA_FORMATS.md), [testing guide](../../../docs/TESTING_GUIDE.md), [sample asset catalog](sample-asset-catalog.md), [runtime launcher guide](runtime-launcher-guide.md), and [editor framework guide](editor-framework-guide.md).

## Cross-cutting principles

1. **Keep reusable definitions independent of front ends.** Shared asset models, codecs, and validation should remain free of SDL and editor-application dependencies. Runtime systems consume definitions; authoring tools edit them.
2. **Separate project data, asset definitions, runtime state, and build output.** Project configuration is not an asset definition; playthrough state is not authoring data; compiled/package output should not silently replace source assets.
3. **Use stable identity and explicit dependencies.** Reuse asset IDs and semantic dependency roles where appropriate. Do not make display names, directory order, or array position persistent identity.
4. **Validate at boundaries.** Project opening, import, asset registration, build, and runtime loading should have clear validation responsibilities and actionable diagnostics.
5. **Keep dependencies one-way.** Shared code must not depend on engine, editor UI, launcher, or packaging tools. Runtime should not link editor applications. Tools may depend on shared contracts and narrowly defined runtime/build interfaces.
6. **Make headless behavior testable.** Data validation, project services, build planning, and deterministic runtime logic should not require a display. GUI/audio-device checks remain separate manual or platform-dependent checks.
7. **Treat every design below as a proposal.** Concrete APIs, schemas, target locations, dependencies, and milestones belong to future implementation tasks after checking current source and roadmap constraints.

## Dialogue and cutscene authoring

**Current state: runtime foundations implemented; authoring workflow remains proposed.**

Phase 17 provides shared dialogue and sequence definitions/codecs and engine runners. `DialogueRunner` handles one active conversation, text reveal, conditional choices/branches, node and choice events, cancellation, and completion notifications. `SequencePlayer` coordinates scenes, text/elements, fades, movement, optional camera transitions, dialogue, events, skip behavior, and completion notifications. The sequence player exposes element views; drawing and audio playback remain the game's responsibility. These contracts are verified in `shared/core/include/retroforge/core/dialogue_definition.hpp`, `shared/core/include/retroforge/core/sequence_definition.hpp`, `engine/core/include/retroforge/engine/dialogue.hpp`, `engine/core/src/dialogue.cpp`, `engine/core/include/retroforge/engine/sequence.hpp`, and `engine/core/src/sequence.cpp`.

Tests `tests/unit/test_dialogue.cpp` and `tests/unit/test_sequence.cpp` cover graph/sequence validation and runtime progression, choices, conditions, events, timing, animation/camera integration, completion, and cancellation/skip behavior. They do not establish a dialogue/cutscene editor or a complete presentation system.

### Proposed responsibility boundary

- **Shared data:** continue to own serializable dialogue/sequence definitions, stable node/choice/scene identifiers, references, and structural validation.
- **Runtime:** continue to own transient playback state and event execution; do not move mutable conversation state into immutable definitions.
- **Authoring UI:** provide graph/scene editing, reference navigation, validation feedback, preview, and safe serialization by using the existing shared definitions and codecs.
- **Presentation integration:** provide a game-owned adapter from dialogue/sequence view data to UI/rendering/audio. Keep text layout, portrait drawing, animation rendering, and audio playback separate from progression and branching.

### Reuse and exclusions

Reuse the event/condition system, asset IDs and registry, validation framework, UI facilities, camera, animation controller, and Phase 18 gameplay audio commands where their contracts fit. Do not create a second dialogue scripting model, duplicate gameplay rules in editor widgets, or imply that a UI authoring workflow exists because runtime definitions/codecs are present. Sequence audio is currently represented as a scene asset reference for the game to play; the player itself does not play it.

### Open decisions

Decide how localization keys and externalized text are represented; how preview supplies gameplay context for conditions/events; how editor preview controls runtime systems safely; whether additional timeline tracks are needed beyond current scene elements/events/dialogue/audio references; and whether saving in-progress conversations/sequences is a requirement. Current `DialogueRunner` and `SequencePlayer` explicitly do not persist active playback.

## Audio authoring and asset pipeline

**Current state: runtime foundation implemented in Phase 18; import, authoring, and media packaging remain proposed.**

Current implementation includes `AudioSystem` / `AudioBackend`, bounded command handoff to `AudioProcessor`, samples and voices, synthesis, music sequencing, transitions/crossfades, bus controls/effects, and `GameAudio` integration with `audio.*` event actions. See `engine/core/include/retroforge/engine/audio.hpp`, `engine/core/src/audio.cpp`, `engine/core/include/retroforge/engine/game_audio.hpp`, and `engine/core/src/game_audio.cpp`. The real-time source contract forbids blocking, allocation, logging, and file I/O in the audio render callback. Device loss is not currently reported by the documented API contract.

Audio tests are registered in `tests/unit/CMakeLists.txt`: `test_audio.cpp`, `test_synth.cpp`, `test_sequencer.cpp`, `test_music_transitions.cpp`, and `test_game_audio.cpp`. They exercise the mixer/backend seam, synthesis/sequencing, transitions/effects, and gameplay integration. The runtime launcher currently generates demonstration samples in memory rather than loading a general authored audio asset pipeline.

### Proposed responsibility boundary

- **Shared data:** typed, versioned definitions for instruments, sound effects, music, and related reusable audio configuration. Existing Phase 18 definitions and codecs are the starting point; do not invent parallel models.
- **Import/conversion tools:** decode supported source media, transform/trim/resample it, and emit documented runtime-consumable sample assets with provenance/settings as needed.
- **Runtime:** retain device/backend ownership, voice mixing, synthesis/playback, sequencing/transport, resource lifetime, and gameplay-facing commands.
- **Editor:** add waveform/sample inspection, instrument configuration, composition/arrangement editing, auditioning, and validation. Preview should use the same runtime behavior or a clearly specified adapter.

### Reuse and exclusions

Reuse stable asset IDs, schema versions, dependency roles, codecs, validation, and the Phase 18 runtime interfaces. Keep device and playback state out of shared definitions. Keep file decoding and disk I/O off the real-time audio thread. Do not treat the existence of `AssetKind::audio` or a runtime sample buffer as proof of a complete file-backed sample-import pipeline. Do not assume every media format is supported unless an implementation and test establish it.

### Open decisions

Choose source decoders and licenses after portability/maintenance review; define the binary sample payload and import metadata; decide resident versus streaming playback and memory limits; define sample conversion quality and channel/rate policy; and specify hot reload, device-loss recovery, and package compatibility. Also decide whether instrument/music editing belongs in a dedicated audio tool or in a broader editor application.

## Editor framework and application

**Status: partial implementation landed in Phase 19; a complete asset-authoring and agent-orchestration environment remains future work.**

Phase 19 added the `retroforge_editor` desktop application and a supporting `RetroForge::EditorFramework` library. The framework now includes project/session/history/settings services, structured asset operations, an in-memory agent task graph, validation/revision workflow, and display-free widget helpers. The app can open a project, browse assets, edit common metadata, save, undo/redo, display diagnostics, and preview sprite layouts and animation frames. See the [Editor Framework and Application Guide](editor-framework-guide.md).

The current capability registry deliberately marks the editor and its asset/task/validation features as `partial`. The app inspector edits only `display_name` and `description`; sprite previews do not show source image pixels because texture assets do not yet identify image files; and the app does not provide an agent-task orchestration UI. `TaskGraph` and the validation workflow are caller-driven library services: callers load and persist task documents and provide any custom validators. The library's structured asset operations support read/query/validate/create/update/remove and PNG import, while media export reports an unsupported operation.

### Proposed responsibility boundary

- **Asset authoring:** expand from common metadata editing to kind-specific editing with shared codecs and validators remaining authoritative.
- **Narrative/audio authoring:** add dialogue, sequence, instrument, sound-effect, and music workflows that reuse existing definitions and runtime APIs.
- **Agent integration:** define explicit persistence, scheduling, external-agent adapters, permission boundaries, and human review around the existing task graph and validation services.
- **Presentation:** keep editor widgets as consumers of shared data/validation contracts; do not duplicate engine rules or claim preview/runtime equivalence where no such path exists.

### Open decisions

Decide which asset kinds receive authoring panels first; how previews obtain media and runtime context; how task documents are discovered, persisted, scheduled, and audited; how external agents are permissioned; and how revision/validation outcomes are surfaced to users.

## Game project manager

**Status: partial project opening and asset discovery are implemented; a complete project manager remains proposed.**

### Implemented foundation and proposed responsibility boundary

Phase 19 adds a version-1 `retroforge.project.json` with a required project name, recursive discovery of JSON `retroforge.asset` documents, and `Project::open` / `Session::open` services. The desktop app can browse for a project folder, open recent projects, inspect discovered assets, save supported metadata edits, and show project diagnostics. The manifest is not yet a rich project configuration: it does not define multiple asset roots, build targets, runtime settings, or package configuration.

The remaining proposed boundary is:
- **Project manifest:** project identity/version, explicit asset roots, game settings, target/runtime settings, and project-level references.
- **Headless project services:** safe project discovery/open/close, root-constrained path resolution, asset enumeration and registry construction, validation orchestration, and explicit save behavior.
- **Editor integration:** project selection and settings UI should call project services rather than own asset semantics.
- **Runtime integration:** runtime receives a validated project or build output through a narrow contract; it does not depend on project-manager UI.

### Reuse and exclusions

Reuse `FileSystem` path-safety behavior, asset IDs, metadata, codecs, registry/dependency resolution, and validation profiles. Keep project configuration separate from asset definitions and playthrough/save state. The existing launcher remains a demonstration harness, not a general project launcher. The editor's project and asset services are partial: the capability registry records the editor as `partial`, and the visible app does not provide full payload authoring, media import, or package management. Do not infer richer project configuration, multi-root support, media discovery, build output, or complete production workflow from current project opening.

### Open decisions

Specify manifest schema/versioning and migration, workspace layout, multiple asset-root behavior, path trust/security rules, registry cache strategy, unsaved-change handling, project upgrade behavior, and whether the headless services are a separate library from the UI application.

## Builder and packaging

**Status: proposed; the current post-build asset copy is not a general builder or packager.**

### Proposed responsibility boundary

- **Build planning:** consume project configuration and a validated asset graph, resolve required dependencies, and produce a deterministic build plan.
- **Asset conversion:** transform editable definitions and imported media into runtime-ready representations without modifying project source.
- **Package creation:** assemble runtime assets, manifests/metadata, and platform outputs into a versioned distributable.
- **Runtime loading:** consume a documented package contract without editor libraries, source authoring files, or build-time tools.

### Reuse and exclusions

Build on project services, shared codecs/validators, dependency resolution, and stable IDs. Report missing references and unsupported asset kinds before output. Keep reusable conversion separate from build orchestration and editor UI. Do not equate `retroforge_runtime_assets` in `runtime/game_launcher/CMakeLists.txt` (which copies the launcher's assets directory beside the executable on each build) with compilation, dependency closure, or package generation. Do not introduce a custom archive format without requirements and alternatives analysis.

### Open decisions

Define package layout/manifest, compression and random-access requirements, platform executable/dependency bundling, reproducibility, incremental cache keys, integrity checks, compatibility/version policy, and whether output is an archive or directory tree. Specify how runtime locates and validates package content.

## Demonstration games

**Status: proposed as maintained consumer projects; the current runtime launcher is a demonstration harness, not a general demo-project system.**

The current `retroforge_runtime` launcher demonstrates rendering, input, UI/menus, inventory, movement, resources, and optional audio. It is built as one executable and copies its own assets directory beside that executable. Some definitions and save slots are created in memory. This is useful integration evidence, but it is not a project template, project discovery workflow, or packaged game. See the [runtime launcher guide](runtime-launcher-guide.md).

### Proposed responsibility boundary

- Demonstration games should consume public shared/engine/runtime contracts and keep game-specific rules/content in their own project boundary.
- Each demo should have a stated teaching or regression purpose, reproducible launch path, and clearly identified assets/configuration.
- Demos should not become dependencies of engine modules or sources of private engine behavior.
- Prefer headless tests for data/configuration and deterministic behavior; use manual checks for visual/audio interaction.

### Open decisions

Decide whether demos are standalone projects, templates, or test fixtures; how they are built/discovered; which are maintained as compatibility examples; and how manual screenshots/audio checks are captured without making GUI/device availability a prerequisite for unit tests.

## Suggested dependency order

A possible order, subject to owner approval and the roadmap:

1. Define the project manifest and headless project services, because authoring/build workflows need a stable project boundary.
2. Define the import and runtime asset packaging contract, extending the existing audio runtime definitions rather than replacing them.
3. Add editor workflows for existing dialogue/sequence and audio definitions using the established codecs and runtime APIs.
4. Add deterministic build planning and packaging around validated project inputs.
5. Grow demonstration projects as consumers of the project, asset, runtime, and package contracts.

This is a dependency suggestion, not a change to the active phase sequence. The owner should reconcile it with the roadmap before scheduling engineering work.

## Evidence and maintenance

The proposal was refreshed after Phase 19 by inspecting current public headers, implementations, focused tests, editor/app CMake composition, the capability registry, and canonical API/data-format/testing documentation. It intentionally does not prescribe unverified APIs, schemas, media formats, or target layouts. When an area receives further implementation, update this document to link its verified guide and record remaining gaps; put authoritative API and schema details in the canonical documents.
