# Future-Area Architecture Proposals

## Status and intent

This document proposes boundaries for future RetroForge work. These are planning recommendations, not implemented architecture contracts, approved milestones, or claims that the named applications and pipelines exist. The active phase and roadmap remain authoritative for engineering sequencing.

The proposals follow the repository's existing separation between shared asset definitions, runtime instances/state, validation, editor tooling, and runtime consumption. See [API contracts](../../../docs/API_CONTRACTS.md), [data formats](../../../docs/DATA_FORMATS.md), the [sample asset catalog](sample-asset-catalog.md), and the [runtime launcher guide](runtime-launcher-guide.md) for current verified foundations.

## Cross-cutting rules

1. **Keep shared definitions independent of front ends.** Reusable asset models, codecs, and validation belong in shared code where they have no SDL or editor dependency. Runtime systems consume validated definitions; editor applications author them.
2. **Separate editable data from runtime state and packaged data.** Project files should remain inspectable and authorable. Runtime state belongs to runtime instances; any compiled representation should be a distinct, versioned output.
3. **Use stable IDs and explicit semantic dependencies.** Do not make display names, directory order, or array position persistent identity. Reuse the common asset metadata/dependency model where suitable.
4. **Validate at boundaries.** Validate definitions and references before build/package, and validate project configuration before opening or launching. Diagnostics should retain stable codes and useful file/field/asset context.
5. **Keep dependencies one-way.** Shared models must not depend on the engine, editor, launcher, or packaging tools. Runtime must not link editor applications. Tools may depend on shared contracts and the specific runtime/build interfaces they need.
6. **Treat proposals as non-binding.** Choose concrete APIs, schemas, dependencies, and target locations only in the implementation task that owns them, after inspecting current source and roadmap constraints.

## Dialogue and cutscene authoring/runtime

**Status: proposed.**

### Responsibility boundary

- **Shared data:** dialogue graph/sequence definitions, stable node and choice identifiers, localized text keys or text payloads, speaker references, conditions, and action/event references.
- **Runtime:** execution state for the active conversation, current node, available choices, condition evaluation, and dispatch of supported actions.
- **Editor:** graph authoring, validation feedback, preview, and navigation. It should edit shared definitions rather than inventing a parallel runtime model.
- **UI integration:** present dialogue through existing UI contracts; keep presentation layout separate from conversation progression and branching logic.

### Dependencies and reuse

Reuse existing character/asset identifiers, validation diagnostics, event/action contracts, and UI presentation facilities where their semantics fit. Dialogue should call a narrow runtime-facing interface for supported gameplay actions rather than directly owning inventory, quest, reputation, or character systems. A cutscene/sequence layer may coordinate dialogue with timed visual/audio actions, but should not duplicate those systems.

### Exclusions

Do not put mutable conversation progress into immutable asset definitions. Do not make the dialogue runtime depend on editor widgets. Do not assume that current character interaction labels or event definitions already provide a complete dialogue graph, scripting language, localization pipeline, or runtime renderer.

### Open decisions

Define whether dialogue and cutscenes are separate asset kinds or a shared sequence model; how localization is represented; how conditions/actions are versioned and validated; how save data records conversation progress; and which UI capabilities are required before authoring can be considered usable.

## Audio authoring, assets, and runtime

**Status: proposed.**

### Responsibility boundary

- **Shared data:** metadata and typed definitions for samples, instruments, effects, patterns/tracks, arrangements, and reusable presets. Large media payloads should remain binary assets rather than JSON arrays.
- **Import/conversion tools:** decode supported source formats, transform/trim/resample media, and emit self-contained RetroForge sample assets with provenance/settings as appropriate.
- **Runtime:** device/backend ownership, voices, mixing/routing, synthesis/playback, sequencing/transport, resource lifetime, and gameplay-facing commands.
- **Editor:** waveform/sample editing, instrument configuration, piano-roll or step-sequencer composition, auditioning, and validation. Editor preview should use the same runtime audio behavior or a clearly specified preview adapter.

### Dependencies and reuse

Use the shared asset ID, schema-version, dependency, codec, and validation conventions. Runtime audio must remain usable without editor applications or source media. Keep SDL types behind engine-owned interfaces. Treat real-time processing as a separate execution boundary: no file I/O, blocking waits, unbounded work, or general-purpose logging in the audio callback. Use bounded command handoff and explicit resource/shutdown ownership.

### Exclusions

Do not place audio-device or playback state in shared immutable definitions. Do not make gameplay depend on editor-only composition objects. Do not require original WAV/OGG/MP3 files to ship when converted self-contained sample assets are intended. Do not assume every decoder or format is enabled merely because a format is mentioned in design documentation.

### Open decisions

Select decoder/backend dependencies only after license, maintenance, portability, and alternatives review. Specify binary sample payload layout, streaming versus resident loading, channel/sample-rate policy, instrument-zone model, sequencing timing, real-time command semantics, and package compatibility. Confirm which current audio contracts are implemented before expanding this proposal; canonical API documentation and current source/tests take precedence over the original design brief.

## Game project manager

**Status: proposed.**

### Responsibility boundary

- **Project configuration:** project identity/version, project root, asset roots, default game settings, target/runtime settings, and references to project assets.
- **Project services:** safe project discovery/open/close, path resolution constrained to the project root, asset enumeration/registry construction, validation orchestration, and explicit save behavior.
- **Editor integration:** project selection and settings UI should call project services; it should not become the owner of asset-definition semantics.
- **Runtime integration:** the runtime should receive a validated project or build output through a narrow interface. It should not depend on the project-manager UI.

### Dependencies and reuse

Reuse FileSystem path-safety behavior, stable asset IDs, common metadata, codecs, registry/dependency resolution, and validation profiles. Keep project configuration distinct from individual asset definitions and from mutable playthrough/save state. The project manager may coordinate tools, but should not absorb importer, validator, or packager implementation.

### Exclusions

Do not treat the current launcher as a project manager: its documented flow is a composed demo with in-memory definitions and a small set of copied runtime assets. Do not infer project discovery, full project registry loading, or project persistence from the existence of sample JSON files. Do not make the engine depend on an editor executable.

### Open decisions

Specify the project manifest and versioning/migration policy, workspace layout, multiple asset-root behavior, path trust rules, registry cache strategy, unsaved-change handling, and whether headless project services are a separate library from the UI application.

## Builder and packaging

**Status: proposed.**

### Responsibility boundary

- **Build orchestration:** consume a project configuration and validated asset graph, resolve required dependencies, and produce a deterministic build plan.
- **Asset conversion:** transform editable definitions and media into runtime-ready representations without changing source project files.
- **Package creation:** assemble runtime assets, metadata/manifests, and required platform outputs into a versioned distributable.
- **Runtime loading:** consume the documented package contract; it should not need editor libraries, authoring source files, or build-time tools.

### Dependencies and reuse

Build on the project manager's project model, shared codecs/validators, asset dependency resolver, and stable IDs. The packager should report missing references and unsupported asset kinds before emitting output. Keep import/conversion reusable by editor and command-line workflows where practical, but keep build orchestration separate from editor UI.

### Exclusions

Do not equate the launcher's current post-build copy of its assets directory with a general asset compiler or package builder. Do not introduce a custom archive format until requirements and alternatives are documented. Do not duplicate validation rules inside packaging code or silently rewrite project source assets.

### Open decisions

Define package layout and manifest, compression and random-access requirements, platform-specific executable bundling, reproducibility guarantees, incremental build/cache keys, integrity checks, compatibility/version policy, and whether output is one archive or a directory tree.

## Demonstration games

**Status: proposed.**

### Responsibility boundary

Demonstration games should be consumers of public engine/runtime contracts, not privileged sources of engine behavior. Each demo should have a clear purpose (for example, movement/collision, UI/inventory, dialogue, or audio), a project/assets entry point, and a reproducible launch/test path.

- Keep game-specific rules and content in the demo project.
- Reuse public definitions and runtime APIs instead of reaching into private engine implementation.
- Keep demo-specific helpers and assets isolated from reusable engine modules.
- Where practical, provide headless tests for data/configuration and deterministic system behavior; use manual runtime checks for visual/audio interaction.

### Dependencies and reuse

Demos may depend on the runtime and public shared/engine APIs. They should not be linked into the engine or used as dependencies of production engine modules. Shared test fixtures belong in test infrastructure only when they are genuinely reusable and do not make demos part of the engine contract.

### Exclusions

Do not infer that the current retroforge_runtime launcher is a general demo-game project system. Its current composition and bundled assets are documented separately in the [runtime launcher guide](runtime-launcher-guide.md). Do not treat sample definitions as a playable game or as proof of a complete project-loading pipeline.

### Open decisions

Decide whether demos are standalone projects, templates, or test fixtures; how they are built and discovered; which are maintained as compatibility examples; and how screenshots/manual checks are captured without making GUI availability a prerequisite for unit tests.

## Suggested dependency order

A possible order, subject to the roadmap and owner approval:

1. Define the project manifest and headless project services, because later tools need a stable project boundary.
2. Establish audio asset payload and runtime contracts alongside the existing audio implementation, keeping import and authoring concerns separate.
3. Define dialogue/sequence data and runtime interfaces after event, character, and UI integration points are explicit.
4. Add build/packaging around validated project inputs and a documented runtime package contract.
5. Build editor workflows and demonstration projects as consumers of the contracts above.

This is a dependency suggestion, not a change to the active phase sequence. The owner should reconcile it with the roadmap before any engineering task is scheduled.

## Evidence and maintenance

This proposal was grounded in the repository's current shared contracts, the existing sample catalog, the editor framework guide, and the runtime launcher guide. It intentionally avoids specifying APIs or file layouts not established by current source. When an area receives implementation work, update this proposal only to link the verified implementation guide and record decisions that remain open; move authoritative API and schema details into the canonical API/data-format documents.
