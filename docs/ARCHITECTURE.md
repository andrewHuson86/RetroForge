# RetroForge Architecture

## Foundation milestone (Phase 0.1)
RetroForge is a modular C++20 game-development system. Shared data and utilities
are consumed by the engine, editor tools, and runtime without making the engine
depend on editor applications.

Initial targets:
- RetroForge::Core — shared foundational library.
- RetroForge::Engine — engine library; depends on Core.
- RetroForge::EditorFramework — editor-facing framework; depends on Core.
- retroforge_runtime — minimal executable; depends on Core and Engine.
- retroforge_tests — foundation tests; links the project libraries.

SDL3 rendering, input, audio, window creation, and Dear ImGui integration are
deferred until their implementation milestones. The foundation introduces no
rendering behavior.

## Phase 1.1 — Shared core types and identifiers
The shared core provides Result and structured errors, a logging sink interface,
UUID-shaped asset IDs, entity IDs, semantic version IDs, 2D math types, colors,
and common classification enums. It remains independent of SDL3 and editor code.

## Phase 1.2 — File and resource utilities
The shared core provides portable FileSystem operations for text I/O, atomic
replacement, directory creation/enumeration, extension detection, relative
resolution, and project-root-constrained resource resolution. Operational
failures use Result and Error.

## Phase 2.1 — Shared asset model
The shared core defines common asset metadata and polymorphic definitions.
Definitions carry stable IDs, kind, schema version, display name, description,
and explicit dependency references. Metadata is validated before registration.
AssetRegistry owns immutable-facing definitions and supports lookup and
deterministic enumeration. Definitions are distinct from runtime instances.

## Phase 2.2 — JSON serialization
JsonAssetDefinitionCodec implements a versioned JSON metadata envelope. It
validates required fields, types, identifiers, schema numbers, dependencies,
and codec/asset kind compatibility. Unknown members are ignored for additive
forward compatibility; unsupported envelope versions fail explicitly.
Typed payloads and schema migrations remain future work.

## Phase 2.3 — Asset dependency and reference resolution
The shared core resolves the complete registered asset graph. A deterministic
depth-first traversal checks that every referenced asset exists, detects
directed dependency cycles, and produces a dependency-first load order. Asset
IDs provide stable tie-breaking for independent assets and dependency edges.

Resolution does not mutate the registry. Missing-reference diagnostics include
the referring asset, missing target, and semantic role. Cycle diagnostics
provide a closed ID path. If the graph is invalid, no load order is returned,
preventing callers from treating a partial traversal as a safe load sequence.
The registry must not be mutated during resolution.
