# Development Progress Log

## 2026-12-23 — Phase 0.1 foundation implementation
**Branch:** phase-0-foundation

**Implemented**
- Root CMake project and Visual Studio 2022 x64 presets.
- Shared core, engine, editor-framework, runtime, and unit-test targets.
- Minimal runtime entry point that prints project identity and version.
- Catch2 FetchContent dependency management for tests.
- Architecture and build/test documentation.

**Validation status**
Not yet executed in a local Windows/MSVC environment. Configure, Debug build,
Release build, runtime launch, and CTest remain required. No successful build or
test result is claimed.

**Known limitations**
- SDL3 and Dear ImGui are intentionally not integrated in this milestone.
- Engine and editor framework contain only identity-level foundation APIs.
- Catch2's initial FetchContent download requires network access when tests are enabled.

## 2026-12-23 — Phase 1.1 core types and identifiers
**Branch:** phase-1-core-types

**Implemented**
- Added structured Error and Result types, including a void specialization.
- Added an injectable logging sink interface; no global logger or concrete sink.
- Added UUID-shaped AssetId generation, parsing, formatting, comparison, and hashing.
- Added distinct EntityId and semantic VersionId value types with comparison and hashing.
- Added 2D vectors, integer/floating rectangles, axis-aligned bounding boxes, RGBA Color, and common enums.
- Added Catch2 tests for identifiers, results, vector arithmetic, and geometry.

**Validation status**
User verified successful Debug and Release builds; all 8 tests passed in each configuration.

**Known limitations**
- AssetId generation relies on the implementation's std::random_device quality; it is not a cryptographic security primitive.
- EntityId allocation/lifetime policy is intentionally deferred.
- Logging sinks are interfaces only; concrete sinks are deferred.

## 2026-12-23 — Phase 1.2 file and resource utilities
**Branch:** phase-1-2-file-resource-utilities

**Implemented**
- Added shared `FileSystem` APIs for text-file I/O, atomic replacement, directory creation/enumeration, extension detection, relative resolution, and project resource-path validation.
- Added temporary-directory unit tests for read/write, missing files, atomic replacement, enumeration, path traversal rejection, and extension handling.
- Updated API contracts and architecture documentation.

**Validation status**
User verified successful Debug and Release builds; all 14 tests passed in each configuration.

**Known limitations**
- Text-file APIs preserve bytes in `std::string`; they do not decode or validate UTF-8.
- Atomic replacement relies on same-directory temporary files and platform rename/replace semantics; durability guarantees vary by filesystem.
- Directory enumeration returns paths but does not impose file-only filtering.
- Project path validation canonicalizes existing path components to detect symlink escapes, but callers must still account for filesystem changes between validation and later file access (TOCTOU).

## 2026-12-23 — Phase 2.1 shared asset model
**Branch:** phase-2-1-shared-asset-model

**Implemented**
- Added common asset metadata: stable ID, concrete kind, schema version, display name, description, and dependency references.
- Added metadata validation for required fields and invalid/duplicate dependency references.
- Added immutable-facing polymorphic asset definitions, distinct from runtime instances.
- Added a format-independent asset definition codec interface for later JSON integration.
- Added an asset registry with registration, ID lookup, duplicate detection, and deterministic enumeration.
- Added unit tests for metadata validation, registration, lookup, duplicate rejection, deterministic ordering, and definition/runtime separation.
- Updated API, architecture, and data-format documentation.

**Validation status**
User verified successful Debug and Release builds; all 21 tests passed in each configuration (0.36 seconds Debug, 0.29 seconds Release).

**Known limitations**
- Registry is intentionally single-threaded and requires external synchronization if shared across threads.
- Dependency target existence and graph/cycle validation are deferred to Phase 2.3.
- JSON serialization implementation and schema policies are deferred to Phase 2.2.
- No concrete game asset types or runtime instances are introduced in this milestone.

## 2026-12-23 — Phase 2.2 JSON asset serialization
**Branch:** phase-2-2-json-serialization

**Implemented**
- Added a versioned `retroforge.asset` JSON envelope and `JsonAssetDefinitionCodec` for common asset metadata.
- Added strict required-field and type validation for identifiers, asset kinds, schema versions, display names, and dependency references.
- Added explicit errors for malformed JSON, invalid metadata, asset-kind mismatches, and unsupported envelope versions.
- Defined additive unknown-field handling and documented the distinction between envelope format version and asset schema version.
- Added nlohmann/json 3.12.0 as a pinned CMake dependency, with an option to use an installed package instead.
- Added nine Catch2 test cases covering metadata round trips, output structure, malformed documents, version handling, kind checks, and invalid metadata.
- Updated API, architecture, data-format, and testing documentation.

**Validation status**
User verified successful Debug and Release builds; all 30 tests passed in each configuration (0.52 seconds Debug, 0.40 seconds Release).

**Known limitations**
- The current shared asset model has no typed payload contract; this codec serializes common metadata and dependency references only.
- The codec deserializes to a metadata-only `AssetDefinition`; concrete typed asset factories and payload serialization are deferred until concrete asset types are defined.
- Asset schema versions are preserved but not migrated. Only the JSON envelope format version is checked for compatibility.
- Unknown JSON object members are ignored; required members and known member types are validated.

## 2026-12-23 — Phase 2.3 asset dependency and reference resolution
**Branch:** phase-2-3-asset-dependency-resolution

**Implemented**
- Added a complete-registry dependency resolver with deterministic depth-first traversal and dependency-first ordering.
- Added structured diagnostics for missing references, including source asset, target asset, and dependency role.
- Added closed-path diagnostics for directed dependency cycles.
- Ensured invalid graphs return no load order rather than a partial sequence; registry contents are not modified.
- Added seven Catch2 test cases for empty graphs, ordering, deterministic tie-breaking, missing references, cycles, shared dependencies, and combined diagnostics.
- Updated API contracts, architecture, and data-format documentation.

**Validation status**
User verified successful Debug and Release builds; all 37 tests passed in each configuration (0.63 seconds Debug, 0.49 seconds Release).

**Known limitations**
- Resolution covers the entire registry; selecting a subset of roots is not supported in this milestone.
- Cycle diagnostics report deterministic DFS back-edge cycles; a graph with overlapping cycles may yield multiple cycle paths.
- Registry mutation during resolution is unsupported; callers must provide thread confinement or external synchronization.

## 2026-12-23 — Phase 3.1 common validation system
**Branch:** phase-3-1-common-validation

**Implemented**
- Added structured validation messages with info, warning, and error severities, stable caller-defined codes, and optional asset/file/field context.
- Added ValidationResult aggregation, severity counts, and compilation eligibility checks; warnings remain non-blocking while errors prevent compilation.
- Added extensible object-level and project-level validator interfaces.
- Added ValidationRunner to execute validators across individual assets or an entire asset registry and aggregate all diagnostics.
- Added explicit diagnostics for null assets and null validator entries.
- Added readable, deterministic diagnostic formatting.
- Added ten Catch2 test cases covering result states, severity behavior, aggregation, object and project validation, null inputs, and formatted output.
- Updated API contracts, architecture, and data-format documentation.

**Validation status**
User verified successful Debug and Release builds; all 47 tests passed in each configuration (0.81 seconds Debug, 0.61 seconds Release).

**Known limitations**
- This milestone defines validator extension points; concrete domain rules for sprite, animation, map, item, and other asset types will be implemented with those asset types.
- Validators execute synchronously and are expected not to mutate the registry or assets during validation.
- Diagnostic codes are caller-defined strings; centralized code catalogs and localization are deferred.


## 2026-12-23 — Phase 3.2 built-in validation rules
**Branch:** phase-3-2-built-in-validation-rules

**Implemented**
- Added `AssetMetadataValidator` for independent validation of common asset metadata fields and dependency entries.
- Added `AssetDependencyGraphValidator` for missing dependency references and directed dependency cycles using the shared resolver.
- Added seven Catch2 test cases covering valid metadata, multiple independent metadata errors, dependency metadata issues, missing targets, cycles, valid graphs, and runner integration.
- Updated CMake, API contracts, architecture, data-format, and progress documentation.

**Validation status**
User verified successful Debug and Release builds; all 54 tests passed in each configuration (0.92 seconds Debug, 0.71 seconds Release).

**Known limitations**
- Built-in rules cover only the common metadata and dependency graph; asset-type-specific payload rules will be added alongside concrete asset types.
- Duplicate display names are not treated as errors because project naming/namespace policy has not yet been defined.
- Dependency graph validation is synchronous and expects the registry not to be mutated during validation.


## 2026-12-23 — Phase 3.3 validation profiles

**Branch:** phase-3-3-validation-profiles

**Implemented**
- Added `ValidationProfile` with exact diagnostic-code configuration, rule enable/disable settings, and optional severity overrides.
- Added editor, runtime, and build profile factories. The editor profile surfaces missing dependency targets and cycles as warnings; runtime and build retain strict validator severities.
- Added profile-aware overloads to `ValidationRunner` while preserving existing call signatures and strict default behavior.
- Added eight Catch2 test cases for configuration validation, filtering, severity overrides, defaults, built-in profiles, and runner integration.
- Updated API contracts, architecture, and data-format documentation.

**Validation results**
- Windows / Visual Studio 2026 Debug: build successful; 62/62 tests passed in 1.07 seconds.
- Windows / Visual Studio 2026 Release: build successful; 62/62 tests passed in 0.79 seconds.

**Status:** Phase 3.3 implementation and user-reported Debug/Release validation complete.

**Known limitations**
- Profile matching uses exact diagnostic codes; wildcard, category, and inheritance rules are not supported.
- Profiles are configured in code and are not persisted as project settings.
- Profiles are applied after validators execute, so disabling a diagnostic does not avoid the underlying validation work.


## 2026-12-23 — Phase 4.1 window and rendering foundation

**Branch:** phase-4-1-window-system

**Implemented**
- Added SDL3 v3.4.22 as a pinned, static CMake dependency with an option to use an installed SDL3 package.
- Added the engine-owned `WindowSystem` API for SDL video initialization, window and renderer creation, resize/quit events, frame clearing/presentation, and deterministic shutdown.
- Added validation for empty window titles and non-positive dimensions before SDL initialization.
- Updated the runtime launcher to open a window, render a clear color, process close events, and shut down cleanly.
- Added four unit test cases for initial/shutdown state, invalid configuration, pre-initialization rendering errors, and event value semantics.
- Updated API contracts, architecture, testing instructions, changelog, and third-party license inventory.

**Validation results**
- Windows / Visual Studio 2026 Debug: build successful; 66/66 tests passed in 1.48 seconds.
- Windows / Visual Studio 2026 Release: build successful; 66/66 tests passed in 1.13 seconds.
- Interactive runtime smoke test: window opened with the expected solid dark-blue background and closed normally using the window close button.

**Status:** Phase 4.1 implementation and user-reported Debug/Release validation, including the interactive window smoke test, complete.

**Known limitations**
- The initial implementation supports one active `WindowSystem` owner because SDL video initialization is process-global.
- Rendering currently clears and presents a single color only; textures, sprites, logical-resolution scaling, pixel-perfect/integer scaling, and rendering layers are deferred.
- The runtime loop uses a simple 16 ms sleep rather than a dedicated frame clock or fixed-step simulation.
- SDL-dependent window creation and event dispatch are not exercised by unit tests, to avoid requiring a desktop/display in the unit-test environment.


## 2026-12-23 — Phase 4.2 pixel-art renderer

**Branch:** phase-4-2-pixel-art-renderer

**Implemented**
- Added `PixelArtRenderer` with a configurable fixed logical resolution and an SDL RGBA render-target texture.
- Added nearest-neighbor scaling, centered aspect-preserving letterboxing, integer scaling when it fits, and fractional fallback when the output is smaller than the logical canvas.
- Added renderer-owned RGBA8 texture creation/destruction and a sprite draw interface with source/destination rectangles, tint, and alpha transparency.
- Added queued rectangle and sprite commands sorted by ascending layer while preserving submission order within each layer.
- Kept rendering independent of camera and entity systems; window output dimensions are queried during presentation so resizing does not change logical coordinates.
- Updated the runtime launcher with a 320 × 180 layered demonstration scene and a generated transparent test sprite.
- Added eight Catch2 test cases for presentation geometry and pre-initialization API contracts.
- Updated architecture, API contracts, testing instructions, and changelog.

**Validation results**
- Windows / Visual Studio 2026 Debug: build successful; 74/74 tests passed in 1.65 seconds.
- Windows / Visual Studio 2026 Release: build successful; 74/74 tests passed in 1.32 seconds.
- Interactive runtime smoke test: layered demonstration scene and transparent checkered sprite rendered as expected; resizing preserved proportions and scaling; window closed normally using the close button.

**Status:** Phase 4.2 implementation and user-reported Debug/Release validation, including the interactive resize/render smoke test, complete.

**Known limitations**
- Textures are created from in-memory RGBA8 data; image-file loading, resource caching, and persistent sprite asset definitions are deferred to Phase 5.
- The renderer supports rectangles and texture-backed sprites only; rotation, scaling filters other than nearest-neighbor, render layers beyond integer ordering, and camera transforms are deferred.
- The initial API is single-window and single-renderer; the `WindowSystem` must outlive the `PixelArtRenderer`.
- The runtime demonstration uses a simple sleep-based loop; frame pacing and fixed-step simulation remain future work.


## 2026-12-23 — Phase 4.3 input and frame timing

**Branch:** phase-4-3-input-frame-timing

**Implemented:** `FixedStepClock`, `InputState`, key and focus events, movable
demo sprite, six test cases.

**Validation:** Linux, GCC 13, Debug, headless: build succeeded, 80/80 tests
passed. Windows build and interactive checks are pending.

**Known limitations:** fixed bindings, keyboard only, no render interpolation.
Diagonal movement is not normalised.


## 2026-12-23 — Phase 4 review

**Phase 4.3:** the owner reports that it passed on Windows and is merged.

**Fixed**
- Renderer stayed initialized after its window shut down.
- Texture ids restarted after reinitialization, so an old handle could name a new texture.
- Fullscreen handling (roadmap 4.1) was missing.
- No automated test covered repeated startup and shutdown.

**Left as is**
- A failed `present` keeps its queued commands until the next `begin_frame`.
- `WindowSystem` never calls `SDL_Quit`, only `SDL_QuitSubSystem`.
- No vsync or interpolation; diagonal movement is not normalised.

**Validation:** Linux, GCC 13.3, Debug, headless (SDL dummy driver): 85/85 tests passed.
Windows build, tests and F11 check have not been run. No leak checker was run.


## 2026-12-23 — Phase 5.1 resource manager

**Branch:** phase-5-1-resource-manager

**Implemented:** `ResourceManager` (cached, reference-counted PNG textures),
`executable_directory`, demo PNG, SDL minimum 3.4, five test cases.

**Validation:** Linux, GCC 13.3, headless: Debug and Release built, 90/90 tests
passed in each. Release runtime started from another directory with dummy drivers.

**Not run:** Windows build and tests, visual check of the demo, leak checker,
system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-23 — Phase 5.2 sprite definitions

**Branch:** phase-5-2-sprite-definitions

**Implemented:** `SpriteDefinition`, `JsonSpriteDefinitionCodec`,
`make_sprite_command`, renderer flipping, demo sprite sheet, five test cases.

**Validation:** Linux, GCC 13.3, headless: Debug and Release built, 95/95 tests
passed in each. Release runtime ran for 3 seconds with dummy drivers.

**Not run:** Windows build and tests, visual check of the demo, leak checker,
system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 5 review

**Fixed**
- Asset serialization threw on text that was not valid UTF-8.
- Sprite definitions had no validator for the validation framework (roadmap 3.1).

**Left as is**
- Nothing checks that a sprite's `texture` dependency names a texture asset.
- Destroying a managed texture directly leaves the manager with a dead handle
  until that resource is fully released.
- Flipping is part of the definition; there is no per-draw override.
- Tint is not part of the definition.
- The demo builds its definitions in code, not from project files.

**Validation:** Linux, GCC 13.3, headless: Debug and Release built, 97/97 tests
passed in each.

**Not run:** Windows build and tests, visual check of the demo, leak checker,
system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 6.1 animation definitions

**Branch:** phase-6-1-animation-definitions

**Implemented:** `AnimationDefinition`, `JsonAnimationDefinitionCodec`,
`AnimationDefinitionValidator`, `AnimationReferenceValidator`, four test cases.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 101/101 tests passed in each.

**Not run:** Windows (MSVC) build and tests, leak checker, system-SDL
(`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 6.2 animation runtime controller

**Branch:** phase-6-2-animation-runtime

**Implemented:** `AnimationController`, demo animated sprite, five test cases.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 106/106 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, visual check of the demo, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 6 review

**Branch:** phase-6-review

**Fixed**
- A moved-from `AnimationController` still reported `playing`; updating it
  dereferenced a null definition.

**Left as is**
- An animation too long for nanosecond timing (over about 292 years per cycle)
  passes validation and is rejected by `start`.
- Completion is reported by `AnimationUpdate::finished`, not a callback.
- Transitions, directional sets and animation offsets (README section 9) are not
  part of steps 6.1 and 6.2.
- `change` compares definition objects, not asset IDs.
- The demo builds its animation in code.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 107/107 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, visual check of the demo, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 7.1 entity management

**Branch:** phase-7-1-entity-management

**Implemented:** `EntityManager`, eight test cases.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 115/115 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, leak checker, system-SDL
(`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 7.2 component framework

**Branch:** phase-7-2-component-framework

**Implemented:** `Component`, `ComponentManager`, eleven built-in components,
ten test cases.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 125/125 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, leak checker, system-SDL
(`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 7 review

**Branch:** phase-7-review

**Fixed**
- `AnimationComponent::last_update` kept its events and `finished` while the
  component was not updated, so a reader saw them again every step. Added
  `Component::on_update_start`.
- During an update, `attach` succeeded although `on_attach` had removed the
  component or destroyed the entity, leaving a pointer that soon dangled.
- Added a test attaching all eleven built-in components.

**Left as is**
- AI controller, ownership and persistence components (README section 10) are not
  in step 7.2; add them with the systems that use them.
- `register_built_in_components` keeps earlier registrations if a later one fails.
- Removals deferred by one update are applied in reverse request order.
- `EventReceiverComponent` has no dispatcher; events are phase 14.
- A second `ComponentManager` on one `EntityManager` is documented as unsupported,
  not rejected.
- Component type names are not serialized, and lookup is by exact class.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 127/127 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, leak checker, system-SDL
(`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 8.1 collision system

**Branch:** phase-8-1-collision

**Implemented:** `CollisionSystem`, collider layers and masks, nine test cases.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 136/136 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, leak checker, system-SDL
(`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-24 — Phase 8.2 character movement

**Branch:** phase-8-2-movement

**Implemented:** `MovementSystem`, movement commands, capability flags, modifier
interface, ten test cases. The demo player now uses them. `MovementComponent`
replaced `direction` with `command.direction`.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 146/146 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, interactive demo checks, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-25 — Phase 8.3 advanced movement

**Branch:** phase-8-3-modes

**Implemented:** movement modes with validated transitions, effects,
`MovementAreaComponent`, perspectives, eight test cases.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 154/154 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, interactive demo checks, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-25 — Model-neutral AI workflow

**Branch:** docs/ai-workflow-fixes

**Implemented:** `AGENTS.md` made tool-neutral, with branch delivery preferred
and patch or ZIP as fallbacks.

**Not run:** build and tests (documentation only).

## 2026-12-25 — Phase 8 review

**Branch:** phase-8-review

**Implemented:** `sweep` hit times now stay below 1 after float rounding (one new
test, seen failing first); fixed a stale comment in `components.hpp`; recorded
accepted limitations in `ARCHITECTURE.md`; added the Phase 9.1 task file.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 155/155 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, interactive demo checks, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-25 — Phase 9.1 tile definitions

**Branch:** phase-9-1-tile-definitions

**Implemented:** `TileDefinition`, codec, object and reference validators, engine
mappings, `AssetKind::tile`, sample assets and 7 tests.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 162/162 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, interactive demo checks, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.

## 2026-12-25 — Phase 9.2 map data and rendering

**Branch:** phase-9-2-map-data

**Implemented:** `MapDefinition`, codec and validators; runtime `Map` with
loading, unloading, merged tile colliders, tile effects and culled drawing;
`ColliderComponent::fixed`; sample map; 7 tests.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 169/169 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, interactive demo checks, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build. The launcher does not
load a map, so map drawing has not been checked by eye.

## 2026-12-25 — Phase 9 review

**Branch:** phase-9-review

**Implemented:** the sample map now has two collision layers, as roadmap 9.2
asks (ladders moved to their own layer; test seen failing first). No engine code
defects found. Decided not to show the map in the launcher yet; recorded
limitations in `ARCHITECTURE.md`; added the Phase 10.1 task file.

**Validation:** Linux, GCC 13.3, headless (SDL built without X11 and Wayland):
Debug and Release built, 169/169 tests passed in each. Release runtime ran for 3
seconds with dummy drivers.

**Not run:** Windows (MSVC) build and tests, interactive demo checks, leak
checker, system-SDL (`RETROFORGE_FETCH_SDL3=OFF`) build.


## 2026-12-25 — Phase 10.1 reusable map pieces

**Branch:** phase-10-1-reusable-map-pieces

**Implemented:** immutable `MapPieceDefinition`, JSON codec and object
validator; reused map layers and object placements; named entry/exit points,
validated named connections, environment settings and bounded trigger
placements; sample piece and headless unit tests.

**Validation:** Not run in this environment. GitHub repository API access was
available, but no local checkout could be obtained (network DNS resolution
failed); no compiler, CMake configure/build, or Catch2 tests were executed.
Windows/MSVC and runtime GUI checks remain unrun.

## 2026-12-26 — Phase 10.1 validation fix

**Branch:** phase-10-1-reusable-map-pieces

**Finding:** GitHub Actions Debug builds succeeded on Ubuntu and Windows, but
CTest failed the map-piece round-trip test on both platforms. The deserializer
held a reference into a temporary parsed JSON document. The document is now
stored for the duration of deserialization before accessing its map-piece data.

**Validation:** The original CI run passed compilation on both platforms;
170/171 tests passed, with only the round-trip test failing. CI for the lifetime
fix is pending. Local builds/tests and interactive runtime checks were not run.


## 2026-12-25 — Phase 10.1 merge and CI follow-up

**Branch:** phase-10-1-reusable-map-pieces (merged as PR #26)

**Completed:** The map-piece deserialization lifetime fix was merged. The
deserializer now retains the parsed JSON document while reading its map-piece
fields.

**Validation:** GitHub Actions run #74 passed on the merged commit
`a1eff30fc18a1fa760ebd9ab94f4bbbca38e4c0b`. Ubuntu 24.04 and Windows jobs
both completed the Debug configure/build and CTest successfully. The owner
merged after local tests and CI passed.

**Not run by this agent:** Local configure/build/CTest, Release configuration,
and interactive runtime GUI checks.

## 2026-12-25 — Phase 10.2 complete world maps

**Branch:** phase-10-2-world-maps

**Implemented:** `WorldData` with `validate_world`; `engine::World` with section
load/unload, transitions, named locations, object references and per-instance
object state; optional origin for `Map::load`; headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja):** Debug and Release builds and
CTest passed, 176/176. `[world]` and `[map]` tests also passed under ASan/UBSan
(leak detection off).

**Not run:** Windows/MSVC, interactive runtime checks. The runtime does not use
`World` yet.

## 2026-12-25 — Phase 10 review

**Branch:** phase-10-review

**Fixed, with tests:** the common metadata validator rejected the `map_piece`
kind; project validation skipped map piece tiles; the map piece codec accepted
other asset kinds and non-integer point or trigger numbers.

**Decided:** a saved world asset comes with the map editor; piece-internal
connections are authoring data. Roadmap marks Phases 9 and 10 done.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja):** Debug and Release builds and
CTest passed, 179/179. The three new tests fail without the source fixes.

**Not run:** Windows/MSVC, sanitizers, interactive runtime checks.

## 2026-12-25 — Phase 11.1 item definitions and instances

**Branch:** phase-11-1-item-definitions

**Implemented:** `ItemDefinition` with codec, object and reference validators and
registry lookup; `engine::ItemInstance` creation and validation; headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 184/184. `[item]` tests also passed under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks. Item instances are not
serialized yet.

## 2026-12-26 — Phase 11.2 inventory subsystem

**Branch:** phase-11-2-inventory

**Implemented:** `engine::Inventory` (limits, add/remove/find/count, split, merge,
atomic transfers, listener, JSON save and load); headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 190/190. `[item]` and `[inventory]` tests also passed under
ASan/UBSan (leak detection off).

**Not run:** Windows/MSVC, interactive runtime checks. The runtime does not use
inventories.

## 2026-12-26 — Phase 11.3 currency

**Branch:** phase-11-3-currency

**Implemented:** `CurrencyDefinition` with codec and validators; `engine::Wallet`
(add, remove, transfer, limits, JSON save and load); conversion and breakdown;
item-backed coins through the new `Inventory::exchange`; headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 195/195. `[currency]` and `[inventory]` tests also passed under
ASan/UBSan (leak detection off).

**Not run:** Windows/MSVC, interactive runtime checks. The runtime does not use
currency.

## 2026-12-26 — Phase 11 review

**Branch:** phase-11-review

**Implemented:** `Inventory::exchange` rejects the same item on both sides, which
replaced stack identities and restored durability; regression test. Recorded the
review decisions, marked Phase 11 done and added the Phase 12.1 task.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 196/196. The new test failed before the fix. CTest also passed
196/196 under ASan/UBSan (leak detection off).

**Not run:** Windows/MSVC, interactive runtime checks.

## 2026-12-26 — Phase 12.1 equipment definitions

**Branch:** phase-12-1-equipment-definitions

**Implemented:** `EquipmentDefinition` and `EquipmentLayout` with codecs and
validators, two asset kinds, samples and headless tests. Moved the item property
JSON code to a private header so both codecs use it.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 201/201.

**Not run:** Windows/MSVC, sanitizers, interactive runtime checks.

## 2026-12-26 — Phase 12.2 equipment runtime

**Branch:** phase-12-2-equipment-runtime

**Implemented:** `engine::Equipment` (equip, unequip, swap, slot, requirement and
restriction checks, derived statistics and weight, durability, events) with
atomic moves to and from `Inventory`; headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 207/207. CTest also passed 207/207 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks. The runtime does not use
equipment.

## 2026-12-26 — Phase 12.3 characters

**Branch:** phase-12-3-characters

**Implemented:** `CharacterDefinition` (codec, validators, sample),
`engine::Character` with inventory, equipment, save and restore, the
`CharacterController` interface, `CharacterReferenceComponent`, and
`Equipment` serialize and load; headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 214/214. CTest also passed 214/214 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks. The runtime does not use
characters.

## 2026-12-26 — Phase 12 review

**Branch:** phase-12-review

**Implemented:** Reviewed Phase 12 against the roadmap; found no defect needing a
code change, so no code or tests changed. Recorded the review decisions and two
limitations, marked Phase 12 done and added the Phase 13.1 task.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 214/214. CTest also passed 214/214 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks.

## 2026-12-26 — Phase 13.1 interaction framework

**Branch:** phase-13-1-interaction

**Implemented:** `engine::InteractionSystem` (range, direction, availability,
prompts, requirements, targets, events, multiple interactions per target),
extended `InteractionComponent`, headless tests and the Phase 13.2 task.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 220/220. CTest also passed 220/220 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use interactions.

## 2026-12-27 — Phase 13.2 chests and containers

**Branch:** phase-13-2-containers

**Implemented:** `ContainerDefinition` with codec and validators,
`engine::Container`, `ContainerReferenceComponent`, `open_container`, headless
tests and the Phase 13 review task.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 226/226. CTest also passed 226/226 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use containers.

## 2026-12-27 — Phase 13 review

**Branch:** phase-13-review

**Implemented:** Reviewed Phase 13 against the roadmap. Fixed collection
continuing after a listener closed the container (including `open_container`
failing after using the key), and a use-after-free when an interaction listener
or receiver handler replaced itself. Recorded the review decisions, marked
Phase 13 done and set Phase 14.1 (task file already present) as current.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 229/229. CTest also passed 229/229 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions.

## 2026-12-27 — Test script process

**Branch:** process-test-script

**Implemented:** Described the owner's test script, patch naming and manual test
upkeep in `AGENTS.md`; moved `MANUALTESTS.md` to `docs/` and tidied it, adding
the animation check.

**Validation:** documentation only; no build or CTest run.

## 2026-12-27 — Phase 14.1 reputation

**Branch:** phase-14-1-reputation

**Implemented:** `reputation_definition` asset with codec and validator,
`engine::ReputationStore` with requirements and save/restore, the
`DomainNotification` contract and headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 235/235. CTest also passed 235/235 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use reputation, so `MANUALTESTS.md` is unchanged.

## 2026-12-27 — Phase 14.2 quest system

**Branch:** phase-14-2-quests

**Implemented:** `quest_definition` asset with codec and validator,
`engine::QuestLog` (requirements, steps and branches, objectives, rewards,
runtime content, save/restore), quest notifications and headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 244/244. CTest also passed 244/244 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use quests, so `MANUALTESTS.md` is unchanged.

**Limitations:** references are checked when a quest is used or loaded, not by
the definition validator; a step added after a `final` step is unreachable.

## 2026-12-27 — Phase 14.3 event and trigger data model

**Branch:** phase-14-3-event-model

**Implemented:** `event_definition` and `trigger_definition` assets with codecs,
conditions, action schemas, runtime-owned definitions, reference checks and
headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds and
CTest passed, 251/251. CTest also passed 251/251 under ASan/UBSan (leak
detection off).

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use events, so `MANUALTESTS.md` is unchanged.

**Limitations:** nested quest content references, step/objective IDs in
conditions and payload fields of `trigger.create` triggers are not checked.

## 2026-12-27 — Phase 14.4 event interpreter

**Branch:** phase-14-4-event-interpreter

**Implemented:** `EventInterpreter`, built-in quest, reputation, variable,
runtime definition and trigger actions, character action handlers, limits,
cancellation, completion reports and headless tests. `trigger.create` gained an
optional `event` parameter so it can target a runtime event.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 262/262 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use events, so `MANUALTESTS.md` is unchanged.

**Limitations:** no built-in handler for messages, dialogue, game or world
state, entities, doors, map change, audio or animation (they fail with
`event.no_handler` until the game registers one). Executions and trigger asset
overrides are not saved. Failed events are not rolled back.

## 2026-12-27 — Phase 14.5 trigger system

**Branch:** phase-14-5-trigger-system

**Implemented:** `TriggerSystem`, `GameplayNotification`, event completion
notifications, trigger ownership and persistence, tile interaction dispatch and
headless tests. `trigger.create` gained optional `owner` and `step`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 272/272 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use triggers, so `MANUALTESTS.md` is unchanged.

**Limitations:** the game must publish gameplay notifications (no area, timer,
container or item adapters). Executions and waiting notifications are not saved.

## 2026-12-28 — Phase 14.6 gameplay integration

**Branch:** phase-14-6-integration

**Implemented:** `quest.report` action, quest refresh after handler actions,
`EventInterpreter::idle()` for the save boundary, seven integration tests and
docs. Roadmap marks 14.4–14.6 done; Phase 14 continues with 14.7–14.9.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 279/279 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use these systems, so `MANUALTESTS.md` is unchanged.

**Limitations:** executions and waiting notifications are not saved. Game code
publishes gameplay notifications and refreshes quests after its own state
changes. The runtime is not wired to events or triggers.

## 2026-12-28 — Phase 14.7 character progression

**Branch:** phase-14-7-progression

**Implemented:** progression definition asset (thresholds, overflow, named
awards, level rewards) with validation and JSON codec; `ProgressionStore`;
experience, level and reward notifications and trigger categories; quest
`experience` reward and `experience.award` action; `tests/unit/test_progression.cpp`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 287/287 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use progression, so `MANUALTESTS.md` is unchanged.

**Limitations:** progression is a separate save document from the character, so
a game must save both together. No level requirement for quests or event
conditions. `ability` rewards need a handler (14.8). Delivery IDs are kept
indefinitely.

## 2026-12-28 — Phase 14.8a abilities and skill trees

**Branch:** phase-14-8a-skill-trees

**Implemented:** ability and skill tree assets with validation and JSON codecs;
`SkillStore` with skill point spending and save/restore; `skill_node_learned`
and `ability_learned` notifications; `ability.grant` action and `ability` reward
handlers; `tests/unit/test_skills.cpp`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 291/291 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use skills, so `MANUALTESTS.md` is unchanged.

**Limitations:** effects and spells are not implemented. Node requirements other
than level and other nodes use a game condition handler; the only built-in cost
is skill points. Skills, progression and character are saved separately.

## 2026-12-28 — Phase 14.8b timed and periodic effects

**Branch:** phase-14-8b-timed-effects

**Implemented:** `effect_definition` asset, validation and JSON codec;
`EffectStore` with stacking, refresh, replacement, dispelling, expiry, ordered
updates and save/restore; effect notifications and trigger categories; `health`
action handler; `tests/unit/test_effects.cpp`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 300/300 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use effects, so `MANUALTESTS.md` is unchanged.

**Limitations:** the chain limit covers applications made directly by handlers
and sinks, not loops through deferred events. `Character::statistics()` does not
include effect modifiers. Effects are saved separately from the character.

## 2026-12-29 — Phase 14.8c spells

**Branch:** phase-14-8c-spells

**Implemented:** `spell_definition` asset, validation and JSON codec; `SpellStore`
with permanent and temporary access, targeting, range, conditions, health and
item costs, charges, cooldowns, character and object use and save/restore;
`EffectStore::can_apply`; `tests/unit/test_spells.cpp`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 306/306 each.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. The runtime
does not use spells, so `MANUALTESTS.md` is unchanged.

**Limitations:** usable items, temporary-access actions and rewards, currency
costs and skill node requirements and costs move to 14.8d. A failure after
payment is not refunded. The game measures distance, confirms targets and answers
conditions.

## 2026-12-29 — Phase 14.8d shared use contract and 14.8 close

**Branch:** phase-14-8d-shared-use

**Implemented:** `UseResult` and one validation check for spells and items;
`ItemUser` with item use data, spell grants and `item_used`; `spell.grant`,
`spell_timed` and `spell_charges`; spell currency costs; skill node requirements
and item and currency costs; `tests/unit/test_use.cpp`.

**14.8 checkpoint review** (by test names and code, headless):

- Tree validation of prerequisites, branches, ranks, costs, references and
  cycles: met (`test_skills`, `test_use`).
- Independent learning from one tree: met.
- Permanent and temporary access, and their persistence: met (`test_spells`).
- Targeting, costs, requirements and results; attacks and world objects: met.
- Immediate, timed and periodic effects; stacking and removal: met
  (`test_effects`).
- Effect notifications activate triggers: met. Recursion is limited for direct
  chains only; loops through deferred events are **not** limited.
- Save/restore of learned abilities and active effects: met.
- Tests of the above: met.

Gaps outside the checkpoint: effect modifiers are not included in
`Character::statistics()` or requirements, effects do not change capabilities,
and weapons do not use the shared use contract.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 312/312 each. The ASan/UBSan run
built the `retroforge_tests` target only.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions on this
work at commit time. The runtime does not use these systems, so `MANUALTESTS.md`
is unchanged.

**Limitations:** a failure while acting is not refunded. A skill payment can fail
partway if an inventory listener spends another required cost.

## 2026-12-29 — Phase 14.9 crafting and Phase 14 review

**Branch:** phase-14-9-crafting

**Implemented:** recipe definitions, validators and JSON codec;
`CraftingService` with `query` and atomic `craft`; `item_crafted` and
`crafting_failed` notifications and trigger categories; `report_crafting`;
`tests/unit/test_crafting.cpp` and a trigger test.

**Phase 14 review** (headless; 14.1–14.7 by test names and earlier log entries,
not a new line-by-line code review; 14.8 as recorded under 14.8d):

- 14.1–14.7 checkpoints have corresponding tests, and they pass.
- 14.9 checkpoint is covered by the new tests.
- Open: the 14.8 gaps and unlimited deferred effect loops. In 14.9: no alternate
  outcomes, equipped tools are not searched, and there is no event action that
  crafts.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 321/321 each. The ASan/UBSan run
built the `retroforge_tests` target only. Running that binary directly, all
tests in one process, had one failure: an `SDL_SetHint` for the dummy video
driver returned false. It passes under CTest.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions on this
work at commit time. The runtime does not use crafting, so `MANUALTESTS.md` is
unchanged.

## 2026-12-29 — Phase 15.1 input abstraction

**Branch:** phase-15-1-input

**Implemented:** gamepad buttons and sticks, `InputContext`, `InputProfile` with
reassignment, `InputSystem` device routing and disconnection, gamepad events in
`WindowSystem`, more keys, and gamepad use in the runtime.
`InputState::key_down` is no longer `noexcept`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 328/328 each. The ASan/UBSan run
built the `retroforge_tests` target only. The Release runtime started with the
dummy video driver and was stopped after 3 seconds.

**Not run:** Windows/MSVC, a physical controller, interactive runtime checks,
GitHub Actions on this work at commit time.

**Limitations:** input profiles are not saved to disk.

## 2026-12-29 — Phase 15.2 player and character assignment

**Branch:** phase-15-2-players

**Implemented:** `PlayerManager` (join, leave, assignment, switching, follow/stay
and follow targets, both player requirements), `CompanionController` (straight
line following), and `Action::switch_character` on Tab and gamepad north.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 333/333 each. The ASan/UBSan run
built the `retroforge_tests` target only.

**Not run:** Windows/MSVC, a physical controller, runtime launch, interactive
checks, GitHub Actions.

**Limitations:** the runtime is not wired to `PlayerManager`, so
`MANUALTESTS.md` is unchanged. Followers do not path around obstacles.
Assignments and companion settings are not saved by the manager.

## 2026-12-29 — Phase 15.3 cameras and split-screen

**Branch:** phase-15-3-cameras

**Implemented:** `Camera`, `SplitScreen`, `PixelArtRenderer::set_view` and
`reset_view`, `PlayerManager::players`.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 339/339 each. The ASan/UBSan run
built the `retroforge_tests` target only. Running that binary directly, all
tests in one process, had one failure: the plain `SDL_SetHint` in
`test_map.cpp` returned false. The Release runtime started with the dummy video
and software render drivers and was stopped after 3 seconds.

**Not run:** Windows/MSVC, interactive runtime checks, a physical controller,
GitHub Actions on this work at commit time.

**Limitations:** the runtime does not use cameras or split screen, so
`MANUALTESTS.md` is unchanged and split screen has not been seen in a window.

**Phase 15 review** (checkpoints against tests by name; not a new line-by-line
review of 15.1 and 15.2): the 15.1, 15.2 and 15.3 checkpoints have headless
tests, and they pass. Open: the runtime uses neither `PlayerManager` nor
`SplitScreen`; input profiles and player assignments are not saved.

## 2026-12-29 — Phase 16.1 player-facing UI framework

**Branch:** phase-16-1-ui

**Implemented:** `Ui`, `parse_ui_screens`, `draw_ui`, a built-in 3x5 font and a
runtime demo menu (M or gamepad Start).

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 346/346 each. The ASan/UBSan run
built the `retroforge_tests` target only. Running that binary directly had one
failure of 346: `SDL_SetHint` in `test_map.cpp` returned false, as in 15.3. The
Debug and Release runtimes started with the dummy video and software render
drivers and were stopped after 3 seconds. The demo screens were rendered
offscreen and looked at, without the flag image.

**Not run:** Windows/MSVC, interactive runtime checks (no menu input), a
physical controller, GitHub Actions on this work at commit time.

**Limitations:** images and sprites are supplied by name from game code; layouts
are not project assets; no mouse input; transitions are a fade-in only.

## 2026-12-29 — Phase 16.2 inventory and equipment interface

**Branch:** phase-16-2-inventory-ui

**Implemented:** `InventoryUi`, the `inventory`, `item_actions`, `equipment` and
`storage` screens, `Equipment::layout_id()` and demo items in the runtime (the
menu's Items button). Five headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 351/351 each. The ASan/UBSan run
built the `retroforge_tests` target only. Running the Debug test binary directly
had one failure of 351: `SDL_SetHint` in `test_map.cpp`, as before. The Debug
and Release runtimes started with the dummy video and software render drivers and
were stopped after 3 seconds. The inventory, item action and equipment screens
were rendered offscreen and looked at, before the last demo items were added.

**Not run:** Windows/MSVC, interactive runtime checks, a physical controller,
GitHub Actions on this work at commit time.

**Limitations:** dropping removes the item with no world pickup; transfer moves
whole stacks; uses with a target are rejected; the screens need UI scale 1.

## 2026-12-29 — Phase 16.3 standard menus

**Branch:** phase-16-3-standard-menus

**Implemented:** `StandardMenus`, `parse_menu_settings`, screen `wrap`, `cancel`
and `sounds`, `Ui::take_sound`, the menu screens in `demo_ui.json` and the
runtime demo (the menu's Title button). Four headless tests.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 355/355 each. The ASan/UBSan run
built the `retroforge_tests` target only. Running the Debug test binary directly
had one failure of 355: `SDL_SetHint` in `test_map.cpp`, as before. The Debug
and Release runtimes started with the dummy video and software render drivers and
were stopped after 3 seconds.

**Not run:** Windows/MSVC, interactive runtime checks, a physical controller,
GitHub Actions on this work at commit time. The new screens were not looked at.

**Limitations:** no audio; no save-game system; the demo keeps saves and settings
in memory; settings cycle with confirm only.

## 2026-12-30 — Phase 16 review

**Branch:** phase-16-review

**Implemented:** fixed stale status messages in `StandardMenus` and
`InventoryUi`, with two headless tests. Decided that the inventory screens need
not fit UI scales above 1. Marked Phase 16 done and added the 17.1 task.

**Validation (Ubuntu 24.04, GCC 13.3, Ninja, SDL built with
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug, Release and
ASan/UBSan (leak detection off) CTest passed, 357/357 each. The ASan/UBSan run
built the `retroforge_tests` target only. Running that binary directly had one
failure of 357: `SDL_SetHint` in `test_map.cpp`, as before. The Debug and Release
runtimes started with the dummy video and software render drivers and were
stopped after 3 seconds.

**Not run:** Windows/MSVC, interactive runtime checks, a physical controller,
GitHub Actions on this work at commit time.


## 2026-12-30 — AI agent readiness foundation

**Branch:** ai-agent-readiness-foundation

**Implemented:** Added `docs/ai/` guidance for agent discovery, game creation workflow, asset production, task format, and validation. Added a versioned JSON Schema and example production task. Linked the guide from the project README and identified AI agent readiness as a cross-cutting initiative in the development roadmap. The documents explicitly distinguish current engine contracts from future orchestration/tooling requirements.

**Validation:** Parsed the task schema and example task as JSON and checked the example's top-level contract fields against the schema's required field list.

**Not run:** C++ build, CTest, runtime/manual checks, full JSON Schema conformance validation, and Windows/MSVC checks. This is a documentation-only change; no local checkout or schema validator was available in this session.

## 2026-12-30 — Phase 19 roadmap expanded for AI production readiness

**Branch:** ai-agent-readiness-foundation

**Planned:** Expanded README Part XI after the current Phase 19.1 editor
application foundation. Added milestones 19.2–19.6 for the machine-readable
capability registry, structured asset operations, agent task/dependency
contracts, reusable role prompts, and validation/revision workflow. Renumbered
the existing shared editor widgets task from 19.2 to 19.7. Updated
docs/DEVELOPMENT_ROADMAP.md to reflect the sequence. No completed phase or
current Phase 17.1 task was changed.

**Validation:** Reviewed the insertion point and confirmed Phase 19 numbering
is sequential from 19.1 through 19.7; confirmed the existing shared editor
widgets requirements were retained under 19.7.

**Not run:** C++ build, CTest, runtime/manual checks, and Windows/MSVC checks.
This is a documentation and roadmap change; the new Phase 19 work remains
planned and has not been implemented.

## 2026-12-30 — Phase 17.1 dialogue system

**Branch:** phase-17-1-dialogue

**Implemented:** `dialogue_definition` assets (speakers, portraits, text speed,
choices, conditional branches, events) with validation, reference checks and a
JSON codec; public condition validation and serialization; a headless
`engine::DialogueRunner` that handles `dialogue.start` and publishes
`dialogue_completed`. No runtime change, so no new manual checks.

**Ran (Ubuntu 24.04, GCC 13.3.0, `SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland
off):** Debug, Release and ASan/UBSan (leak detection off) CTest passed, 363/363
each. The Release test binary run directly failed one of 363, the known
`SDL_SetHint` check. The Debug and Release runtimes started with the dummy video
and software render drivers and were stopped after 3 seconds.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions. NPC use is
tested with a published interaction notification, not through
`InteractionSystem`.

## 2026-12-30 — Phase 17.2 cutscene and screen sequences

**Branch:** phase-17-2-sequences

**Implemented:** `sequence_definition` assets with validation, reference checks
and a JSON codec; a headless `engine::SequencePlayer` (timed and waiting scenes,
text reveal, moving and animated elements, dialogue, camera, events, input
blocking, skip, completion); the `sequence.start` action and the
`sequence_completed` trigger. No runtime change, so no new manual checks.

**Ran (Ubuntu 24.04, GCC 13.3.0, `SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland
off):** Debug, Release and ASan/UBSan (leak detection off) CTest passed, 372/372
each. The Release test binary run directly failed one of 372, the known
`SDL_SetHint` check. The Debug and Release runtimes started with the dummy video
and software render drivers and were stopped after 3 seconds.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions.

## 2026-12-30 — Phase 17 review

**Branch:** phase-17-review

**Fixed:** a sequence treated any running dialogue as its scene's own, so it
could wait for, skip or cancel a conversation it had not opened.
`DialogueRunner::conversation()` now identifies each one; a regression test
failed before the fix.

**Decided:** the runtime need not draw dialogue or sequences before Phase 18;
audio does not depend on it. Both stay in the known issues.

**Ran (Ubuntu 24.04, GCC 13.3.0, Ninja, `SDL_UNIX_CONSOLE_BUILD=ON`, X11 and
Wayland off):** Debug, Release and ASan/UBSan (leak detection off) CTest
passed, 373/373 each. The Release test binary run directly failed one of 373,
the known `SDL_SetHint` check. The Debug and Release runtimes started with the
dummy video and software render drivers and were stopped after 3 seconds.

**Not run:** Windows/MSVC, interactive runtime checks, GitHub Actions.

## 2026-12-30 — Phase 18.1 audio backend

**Branch:** phase-18-1-audio-backend

**Added:** `AudioSystem`, `AudioBackend`, `AudioProcessor`, the SDL3 backend, a
test tone on T in the runtime, and `tests/unit/test_audio.cpp`.

**Ran (Ubuntu 24.04, GCC 13.3.0, Ninja, `SDL_UNIX_CONSOLE_BUILD=ON`, X11 and
Wayland off):** Debug and Release CTest passed, 380/380 each. The Release test
binary run directly failed one of 380, the known `SDL_SetHint` check. The audio
tests alone passed 30 repeated runs, and once each under TSan and ASan/UBSan
(leak detection off; SDL and Catch2 not instrumented). Debug and Release runtimes
started with dummy video, software render and dummy audio and were stopped after
3 seconds; without the audio hint, Release reported no audio device and kept
running.

**Limitations:** `SDL_PutAudioStreamData` is called in the callback and SDL may
lock or allocate inside it.

**Not run:** Windows/MSVC, audible output, the T key, real audio devices, GitHub
Actions.

## 2026-12-30 — Phase 18.2 mixer, voices and samples

**Branch:** phase-18-2-mixer

**Added:** mixing, voices and in-memory samples in `AudioProcessor`
(`AudioSystem::mixer()`), Y and U demo sounds in the runtime, mixer tests.

**Ran (Ubuntu 24.04, GCC 13.3.0, Ninja, `SDL_UNIX_CONSOLE_BUILD=ON`, X11 and
Wayland off):** Debug and Release CTest passed, 387/387 each. The Release test
binary run directly failed one of 387. The audio tests passed 30 repeated runs,
and once each under ASan/UBSan (leak detection off) and TSan (SDL and Catch2 not
instrumented). Debug and Release runtimes started with dummy video, software
render and dummy audio and were stopped after 3 seconds.

**Limitations:** no sample asset file format or loader; no loop points, position
query or gain ramping.

**Not run:** Windows/MSVC, audible output, the Y, U and T keys, real audio
devices, GitHub Actions.

The push failed (no GitHub credentials); delivered as `phase-18-2-mixer.patch`.

## 2026-12-30 — Phase 18.3 synthesizer and instruments

**Branch:** phase-18-3-synth

**Added:** instrument and sound-effect definitions, codecs and validators;
`SynthVoice` and `AudioProcessor::play_note`; I and O previews; synth tests.

**Ran (Ubuntu 24.04, GCC 13.3.0, CMake 4.5.2, Ninja Multi-Config,
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds;
CTest passed 394/394 in each. The Release test binary run directly passed 393 of
394 (known `SDL_SetHint` issue). Debug and Release runtimes started with dummy
video and audio and were stopped by a 3 second timeout.

**Limitations:** no band limiting, live note-off or random effect generator.

**Not run:** Windows/MSVC, audible output, the I and O keys, sanitizers, GitHub
Actions.

The push failed (no GitHub credentials); delivered as `phase-18-3-synth.patch`.

## 2026-12-30 — Phase 18.4 music sequencer and transport

**Branch:** phase-18-4-sequencer

**Added:** `music_definition` asset, codec and validators; frame-accurate
sequencer and transport in `AudioProcessor`; held and released synth notes; P, K
and L demo controls in the runtime; sequencer tests.

**Ran (Ubuntu 24.04, GCC 13.3.0, Ninja Multi-Config,
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds of
the test and runtime targets; CTest passed 402/402 in each. The Release test
binary run directly passed 401 of 402 (known `SDL_SetHint` issue). Debug and
Release runtimes started with dummy video and audio and were stopped by a 3
second timeout.

**Limitations:** one song at a time; no seek or runtime loop-region change;
`ResourceManager` does not load music.

**Not run:** Windows/MSVC, audible output, the P, K and L keys, sanitizers,
GitHub Actions.

The push failed (no GitHub credentials); delivered as `phase-18-4-sequencer.patch`.

## Phase 18.5 — dynamic music, transitions and processing

**Added:** two-deck music switching (immediate, bar, loop end) with crossfades,
fades and cancellation; rate, pitch and loop-region changes; voice rate; per-bus
effects; demo keys N, B, H, G, V, C; 9 test cases.

**Ran (Ubuntu 24.04, GCC 13.3.0, `SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland
off):** Debug (Ninja Multi-Config) and Release (Unix Makefiles, because repeated
command timeouts stalled the Ninja Release build) builds of the test and runtime
targets; CTest passed 411/411 in each. Each test binary run directly passed 410
of 411 (known `SDL_SetHint` issue). Both runtimes started with dummy video and
audio and were stopped by an 8 second timeout.

**Not run:** Windows/MSVC, audible output, the new keys, sanitizers, GitHub
Actions.

## Phase 18.6 — gameplay and event integration

**Branch:** phase-18-6-audio-events

**Added:** `GameAudio`, audio event action handlers and schemas,
`MusicTransition::keep_current`; 7 test cases.

**Fixed:** `TriggerSystem` refused `sequence_completed`, and `payload_field` did
not give it `key`, so scene triggers never fired.

**Ran (Ubuntu 24.04, GCC 13.3.0, Ninja Multi-Config,
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and Release builds of
the test and runtime targets; CTest passed 418/418 in each. Each test binary run
directly passed 417 of 418 (known `SDL_SetHint` issue). Both runtimes started
with dummy video and audio and were stopped by an 8 second timeout.

**Limitations:** the runtime does not use the event interpreter, so audio actions
are covered only by device-free tests; songs cannot be unloaded from
`GameAudio`.

**Not run:** Windows/MSVC, audible output, manual key checks, sanitizers, GitHub
Actions.

## Phase 18.7 — save-game system

**Branch:** phase-18-7-save-game

**Added:** `save_game.hpp` (versioned, checksummed document, migrations, atomic
file write, rollback), `World::capture/check/restore`,
`PlayerManager::state/restore`, `TriggerSystem::check`,
`EventInterpreter::updating`; 5 test cases.

**Ran (Ubuntu 24.04, GCC 13.3.0, CMake 4.5.2, Ninja Multi-Config,
`SDL_UNIX_CONSOLE_BUILD=ON`, X11 and Wayland off):** Debug and
Release builds of the test and runtime targets; CTest passed 423/423 in each.
Each test binary run directly passed 422 of 423 (the failure inspected was the
known `SDL_SetHint` check). Both runtimes started with dummy video and audio and
were stopped by an 8 second timeout. `git diff --check` was clean.

**Limitations:** progression, skill, spell and effect stores are saved in
the tests only while empty (their serializers have their own tests); the runtime
does not use the save system.

**Not run:** Windows/MSVC, manual checks, sanitizers, GitHub Actions.

**Fix after the owner's Windows build:** MSVC C2666 in `save_game.cpp` (ambiguous
JSON comparison with a string). Debug and Release rebuilt on Ubuntu (GCC
13.3.0); CTest passed 423/423 in each. MSVC not run by the agent.

## 2026-12-31 — Phase 18 review

**Branch:** phase-18-review

**Reviewed by reading:** `save_game`, `audio`, `game_audio` (source and
headers), `sequencer.cpp`, `synth.cpp`, `audio_effects.cpp`,
`sdl_audio_backend.cpp`, against README Phase 18, section 8.1 and the roadmap.

**Not reviewed:** tests, asset definitions, codecs and validators (except the
music header), the serializers of the stores, world and players, and the runtime.

**Result:** no code changed, so no tests added. Recorded three known issues. The
missing `GameAudio` controls need action schema changes and a build, which this
session did not have. Marked Phase 18 done and added the 19.1 task.

**Not run:** every build and test (no checkout, documentation only), sanitizers,
Windows/MSVC, manual checks, GitHub Actions.

## 2026-12-31 — Phase 19.1 editor application foundation

**Branch:** phase-19-1-editor-foundation

**Done:** editor framework (project, session, history, settings), the
`retroforge_editor` SDL3 and Dear ImGui v1.92.9b-docking application, the sample
project file, 7 tests and manual checks. Added option `RETROFORGE_BUILD_EDITOR`.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja:** Debug and Release built; CTest passed
430/430 in each. The editor opened `samples` with SDL's dummy video driver and was
stopped by a timeout. One temporary, uncommitted screenshot build showed the
default layout with an asset selected. `git diff --check` was clean.

**Not run:** Windows/MSVC, manual checks (no interaction was possible), folder
dialog, sanitizers, GitHub Actions.

## 2026-12-31 — Phase 19.2 capability registry

**Branch:** phase-19-2-capability-registry

**Done:** `docs/ai/capabilities.json` (29 asset kinds, project file, editor
limits), `docs/ai/CAPABILITIES.md`, 4 tests checking the registry against the
codecs and sources, removed a stale asset kind list in `DATA_FORMATS.md`, and
added the 19.3 task. Nested payload fields, value constraints and engine system
operations are not in the registry.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, editor off, SDL console build:** Debug
and Release built; CTest passed 434/434 in each. `git diff --check` was clean.

**Not run:** editor application build, Windows/MSVC, sanitizers, GitHub Actions.
No manual checks added (no runtime behaviour changed).

## 2026-12-31 — Phase 19.3 structured asset operations

**Branch:** phase-19-3-asset-operations

**Done:** `editor::AssetOperations` (create, read, update, validate, query;
delete and media import/export report `unsupported_operation`), `Project::add`
and `load_issues`, 8 tests, registry revision 2, contracts and the 19.4 task.

**Run on Ubuntu 24.04, GCC 13.3.0, editor off, SDL console build without X11 or
Wayland:** Debug (Ninja) and Release (Unix Makefiles) built, resumed after
command time limits; CTest passed 442/442 in each. `git diff --check` was clean.

**Not run:** editor application build, Windows/MSVC, sanitizers, GitHub Actions.
No manual checks added (no runtime behaviour changed).

## 2026-12-31 — Phase 19.4 agent task framework

**Branch:** phase-19-4-agent-tasks

**Done:** `editor::parse_task` and `TaskGraph` (validation, dependencies,
readiness, ordering, transitions, evidence, affected tasks, asset tracing),
optional `input_assets`, `evidence` and `blocked_reason` in the version 1
schema (asset IDs must now be UUIDs), 7 tests, registry revision 3, docs and the
19.5 task.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, editor off, SDL console build without
X11 or Wayland:** Debug and Release built, resumed after command time limits;
CTest passed 449/449 in each. The schema passed Python `jsonschema` 4.26 checks:
the example conforms and nine invalid variants are rejected. `git diff --check`
was clean.

**Not run:** editor application build, Windows/MSVC, sanitizers, GitHub Actions.
No manual checks added (no runtime behaviour changed).

## 2027-01-01 — Phase 19.5 agent prompts and roles

**Branch:** phase-19-5-agent-prompts

**Done:** version 1 prompt library in `docs/ai/prompts/` (15 roles and shared
instructions), `tests/unit/test_agent_prompts.cpp` (2 tests) and the 19.6 task.

**Run:** the three JSON examples parse; the two task examples pass a Python check
of required and allowed top-level fields (not full schema validation);
`git apply --check` passed against stand-in copies of the changed lines.

**Not run:** C++ build and CTest (no checkout or write access), so the new tests
have not been compiled; Windows/MSVC; GitHub Actions. No manual checks added
(no runtime behaviour changed).

## 2027-01-01 — Phase 19.6 validation and revision workflow

**Branch:** phase-19-6-validation-workflow

**Done:** `editors/framework` `validation_workflow.hpp` (reports, revision,
completion, revalidation), `TaskGraph::record`, project name and root accessors,
5 tests, report format in `VALIDATION.md`, registry revision 4, prompt library
version 2 and the 19.7 task.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, editor off, SDL console build without
X11 or Wayland:** Debug and Release built, resumed after command time limits;
CTest passed 456/456 in each.

**Not run:** editor application build, Windows/MSVC, sanitizers, GitHub Actions.
No manual checks added (no runtime behaviour changed).

## 2027-01-01 — Phase 19.7 shared editor widgets

**Branch:** phase-19-7-editor-widgets

**Done:** `editors/framework` `widgets.hpp`, `Session::set_value`, drawn widgets
in `editors/app` (asset list, ID, references, sprite and animation preview,
folder check, issue text), 4 tests with an animation fixture, manual checks,
registry revision 5 and the Phase 19 review task. No drawn numeric, color,
enumeration, event, character or item control: the editor cannot edit those.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
without X11 or Wayland:** built (resumed after command time limits); CTest passed
460/460. The editor started with the dummy video driver and ran until stopped
after 3 s.

**Not run:** Release build, Windows/MSVC, manual GUI checks, sanitizers,
GitHub Actions.

## 2027-01-01 — Phase 19 review

**Branch:** phase-19-review

**Done:** reviewed `editors/` against README Phase 19. Fixed one defect: the
Errors panel (`Project::issues`) ran only metadata and dependency validators, so
typed reference errors were not shown. It now shares the validator list with
asset operations; 1 test, seen to fail before the fix. Added the 20.1 task and a
manual check. Remaining gaps are in `STATUS.md`; the 19.7 widgets without a
drawn control are left for the Phase 20 editors. `docs/ai/` was covered by its
existing tests, not reread line by line.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, editor on, SDL console build without
X11 or Wayland:** Debug and Release built (resumed after command time limits);
CTest passed 461/461 in each. Both editor builds opened `samples` with the dummy
video driver and ran until stopped after 3 s.

**Not run:** Windows/MSVC, manual GUI checks, sanitizers, GitHub Actions.

## 2027-01-01 — Phase 20.1 duplicate detection

**Branch:** phase-20-1-content-duplicates

**Done:** `find_duplicate_names` (merged earlier without a log entry): groups
assets by kind and ASCII case-insensitive display name, ignoring empty names;
2 tests. Added `find_duplicate_content`: groups assets with equal JSON apart
from ID, display name and description; 2 tests. Added the API contracts for
both. Neither has a UI, asset operation or capability registry entry yet.
Textures name no image file, so otherwise equal texture documents are grouped.
No manual checks added (no runtime behaviour changed).

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
with X11 and Wayland off:** built (resumed after command time limits); CTest
passed 465/465.

**Not run:** Release build, Windows/MSVC, manual GUI checks, sanitizers,
GitHub Actions.

## 2027-01-01 — Phase 20.1 texture image files

**Branch:** phase-20-1-texture-files

**Done:** Texture assets may name a PNG (`texture.file`, from the project root):
typed definition, codec and validator in shared core. Asset operations and the
editor check that the file is inside the project, exists and has a PNG
signature. Updated the capability registry, formats, contracts, editor preview
note and manual checks; 2 tests added. Media import, remove and preview remain.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
with X11 and Wayland off:** built (resumed after command time limits); CTest
passed 467/467. The editor opened `samples` with the dummy video driver and ran
until stopped after 3 s.

**Not run:** Release build, Windows/MSVC, manual GUI checks, sanitizers,
GitHub Actions.

## 2027-01-01 — Phase 20.1 PNG import

**Branch:** phase-20-1-media-import

**Done:** `AssetOperations::import_media` copies a PNG into the project and
creates its texture asset. It now takes a destination path and returns a
`WriteReport`. Updated the capability registry and contracts; 1 test added.
No editor UI, so no manual runtime checks. Remove and preview remain.

**Not run:** nothing was built or tested (no checkout available), Windows/MSVC,
GitHub Actions. The patch was written from files read through the GitHub API
and was not applied to a real clone.

## 2027-01-01 — Phase 20.1 asset removal

**Branch:** phase-20-1-asset-remove

**Done:** `AssetOperations::remove` deletes an asset's document, returns a
`WriteReport` and refuses assets in use or changed on disk. Images stay. Updated
the capability registry, contracts and AI docs; 2 tests added. No editor UI, so
no manual runtime checks. Preview remains.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
with X11 and Wayland off:** `main` (including the previously unbuilt PNG import)
built and passed CTest 468/468; this branch built and passed CTest 470/470.

**Not run:** Release build, Windows/MSVC, manual GUI checks, sanitizers,
GitHub Actions.

## 2027-01-01 — Phase 20.1 image preview

**Branch:** phase-20-1-preview

**Done:** The editor previews texture images and draws sprites from their
texture's image, with nearest sampling. Added `preview_image_path` and
`image_region` to the display-free widgets; 1 test added. Updated contracts, AI
docs and manual checks. Import and remove in the editor UI remain.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
with X11 and Wayland off:** built (resumed after command time limits); CTest
passed 471/471. Texture and sprite previews were checked in screenshots from the
dummy video driver, using a temporary hook that was not committed.

**Not run:** Release build, Windows/MSVC, manual GUI checks, sanitizers,
GitHub Actions.

## 2027-01-01 — Phase 20.1 import and remove in the editor

**Branch:** phase-20-1-editor-import-remove

**Done:** `Session::import_media` and `Session::remove_asset` wrap asset
operations; the editor adds File > Import PNG... and Remove asset... in the
Inspector. Updated contracts, capability registry, AI docs and manual checks;
1 test added.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
with X11 and Wayland off:** built (resumed after command time limits); CTest
passed 472/472. The editor opened a copy of `samples` with the dummy video
driver and ran until stopped after 3 s.

**Not run:** Release build, Windows/MSVC, manual GUI checks (the new menu item,
button and dialogs were never clicked or seen), sanitizers, GitHub Actions.

## 2027-01-01 — Phase 20.1 kind filter and duplicates in the editor

**Branch:** phase-20-1-editor-filter-duplicates

**Done:** The Assets panel has a Kind filter and a Duplicates only view. Added
`asset_kinds`, `duplicate_groups` and `duplicate_choices` to the display-free
widgets; 1 test added. Updated contracts and manual checks.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug, editor on, SDL console build
with X11 and Wayland off:** built; CTest passed 465/473. The 8 failures also
occur on unmodified `main` (`5179f55`). With the files that commit added moved
aside, the same binaries passed 473/473. The Duplicates only view was checked in
a dummy video driver screenshot, using a temporary hook that was not committed.

**Not run:** Release build, Windows/MSVC, manual GUI checks (no clicking),
sanitizers, GitHub Actions.

## Phase 20.1 dependents and review; sample fixes

**Branch:** phase-20-1-samples-dependents

**Done:** Cleared `group` on the 8 immediate sample effects, which also resolved
the item references to them. Removed `samples/terrain_blink.animation.json`, a
copy of the `tests/data` fixture that the manual tests add to a project copy. The
Inspector now lists dependents (`dependent_list`; 1 test added). Reviewed 20.1
against its task file: the checkpoint is met; moving and renaming asset files is
not implemented. Next task file: `docs/prompts/phase-20-2.md`.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug and Release, editor on, SDL
console build with X11 and Wayland off:** built; CTest passed 474/474 in both.

**Not run:** Windows/MSVC, the new Inspector list on screen, other manual GUI
checks, sanitizers, GitHub Actions.

## Phase 20.2a sprite editing library

**Branch:** phase-20-2a-sprite-editing

**Done:** Split step 20.2. Added `sprite_editing.hpp` (grid region selection,
integer-zoom mapping, PNG size, create and update sprite) with 4 tests. The
editor screen and palette metadata move to `docs/prompts/phase-20-2b.md`. No
runtime behaviour or data format changed.

**Run on Ubuntu 24.04, GCC 13.3.0, Ninja, Debug and Release, editor on, SDL
console build with X11 and Wayland off:** built; CTest passed 478/478 in both.

**Not run:** Windows/MSVC, manual GUI checks, sanitizers, GitHub Actions.
