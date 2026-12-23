# RetroForge Architecture

## Foundation milestone (Phase 0.1)

RetroForge is a modular C++20 game-development system. Shared data and utilities
are consumed by the engine, editor tools, and runtime without making the engine
depend on editor applications.

Initial build targets:
- RetroForge::Core — shared foundational library.
- RetroForge::Engine — engine library; depends on Core.
- RetroForge::EditorFramework — editor-facing framework; depends on Core.
- retroforge_runtime — minimal executable; depends on Core and Engine.
- retroforge_tests — foundation tests; links the project libraries.

The editor framework is intentionally not linked into the runtime. SDL3 rendering,
input, audio, window creation, and Dear ImGui integration are deferred until their
implementation milestones. The foundation introduces no rendering behavior.

## Phase 1.1 — Shared core types and identifiers

The shared core library now provides:
- Result and structured error types.
- A logging sink interface without a concrete global logger.
- UUID-shaped asset identifiers, distinct entity identifiers, and semantic version identifiers.
- 2D integer/floating vectors, rectangles, axis-aligned bounding boxes, and RGBA colors.
- Small shared classification enums.

The core module remains independent of SDL3, editor code, and platform-specific
APIs. Asset ID generation uses the standard library random source; identifiers
can be parsed, formatted, compared, and hashed.

## Dependency policy

CMake FetchContent retrieves Catch2 v3.8.1 for tests. Catch2 is test-only and is
not linked into runtime libraries. SDL3 will be evaluated at the first milestone
that needs platform, window, input, audio, or rendering functionality. Dear ImGui
will be introduced with the editor UI milestone. Record each dependency's purpose
and license in THIRD_PARTY_LICENSES.md.

CMake 3.25 or newer is required. CMakePresets.json provides Visual Studio 2026
x64 configure settings and Debug/Release build and test presets. Tests and
Catch2 fetching are controlled by RETROFORGE_BUILD_TESTS and
RETROFORGE_FETCH_CATCH2; initial test configuration requires network access.

## Phase 1.2 — File and resource utilities

The shared core provides portable filesystem operations through `FileSystem`: text-file reads and writes, atomic replacement, directory creation and sorted enumeration, lowercase extension detection, relative resolution, and project-root-constrained resource resolution. The API reports operational failures using the existing `Result` and `Error` contracts. It uses the C++ standard library and platform-specific replacement behavior only where needed for atomic writes.
