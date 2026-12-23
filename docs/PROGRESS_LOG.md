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
Not executed in this environment. The code has not been compiled with MSVC or run under CTest. The user should configure/build Debug and Release and run CTest locally before treating this milestone as complete.

**Known limitations**
- AssetId generation relies on the implementation's std::random_device quality; it is not a cryptographic security primitive.
- EntityId allocation/lifetime policy is intentionally deferred.
- Serialization support is deferred to Phase 2.
- Logging sinks are interfaces only; concrete sinks are deferred.

## 2026-12-23 — Phase 1.2 file and resource utilities
**Branch:** phase-1-2-file-resource-utilities

**Implemented**
- Added shared `FileSystem` APIs for text-file I/O, atomic replacement, directory creation/enumeration, extension detection, relative resolution, and project resource-path validation.
- Added temporary-directory unit tests for read/write, missing files, atomic replacement, enumeration, path traversal rejection, and extension handling.
- Updated API contracts and architecture documentation.

**Validation status**
Implementation committed for local Windows/MSVC validation. No build or test result is claimed from this environment. Run the Debug and Release build/test presets before marking this milestone complete.

**Known limitations**
- Text-file APIs preserve bytes in `std::string`; they do not decode or validate UTF-8.
- Atomic replacement relies on same-directory temporary files and platform rename/replace semantics; durability guarantees vary by filesystem.
- Directory enumeration returns paths but does not impose file-only filtering.
- Project path validation canonicalizes existing path components to detect symlink escapes, but callers must still account for filesystem changes between validation and later file access (TOCTOU).
