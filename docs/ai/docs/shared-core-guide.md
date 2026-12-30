# Shared Core Guide

## Purpose and boundary

`RetroForge::Core` is the reusable C++20 foundation in `shared/core`. It supplies platform-neutral data types, identifiers, filesystem helpers, asset-definition contracts, serialization, dependency analysis, and validation. The library is built as `retroforge_core` and exported through the `RetroForge::Core` CMake alias.

Shared core must remain independent of SDL and editor code. Its public headers are under `shared/core/include/retroforge/core/`; implementations are under `shared/core/src/`. The target exposes its include directory and requires C++20. Its only direct private linked dependency is `nlohmann_json::nlohmann_json` (see [shared-core CMake](../../shared/core/CMakeLists.txt)).

## Module map

| Responsibility | Public headers | Implementation / notes |
|---|---|---|
| Result and errors | [result.hpp](../../shared/core/include/retroforge/core/result.hpp) | Header-only `Result<T>` / `Result<void>` and structured `Error`. Errors carry category, stable code, and message. |
| Logging boundary | [logging.hpp](../../shared/core/include/retroforge/core/logging.hpp) | Header-only `ILogger` interface; no global logger implementation is supplied. |
| IDs and versions | [identifiers.hpp](../../shared/core/include/retroforge/core/identifiers.hpp), [version.hpp](../../shared/core/include/retroforge/core/version.hpp) | [identifiers.cpp](../../shared/core/src/identifiers.cpp), [version.cpp](../../shared/core/src/version.cpp). Asset IDs, entity IDs, semantic version IDs, parsing/formatting, and hashing. |
| Geometry and common enums | [math.hpp](../../shared/core/include/retroforge/core/math.hpp), [enums.hpp](../../shared/core/include/retroforge/core/enums.hpp), [movement_capability.hpp](../../shared/core/include/retroforge/core/movement_capability.hpp) | Small value types and shared classifications; no renderer or SDL types. |
| Filesystem | [filesystem.hpp](../../shared/core/include/retroforge/core/filesystem.hpp) | [filesystem.cpp](../../shared/core/src/filesystem.cpp). Text I/O, atomic replacement, directory creation/enumeration, extension handling, and constrained path resolution. |
| Common asset model and registry | [asset_model.hpp](../../shared/core/include/retroforge/core/asset_model.hpp), [asset_registry.hpp](../../shared/core/include/retroforge/core/asset_registry.hpp) | [asset_model.cpp](../../shared/core/src/asset_model.cpp), [asset_registry.cpp](../../shared/core/src/asset_registry.cpp). Metadata, dependency references, immutable-facing definitions, codec interface, registration and lookup. |
| Dependency graph | [asset_dependency_resolver.hpp](../../shared/core/include/retroforge/core/asset_dependency_resolver.hpp) | [asset_dependency_resolver.cpp](../../shared/core/src/asset_dependency_resolver.cpp). Deterministic dependency-first ordering and missing-target/cycle diagnostics. |
| Serialization | [json_asset_definition_codec.hpp](../../shared/core/include/retroforge/core/json_asset_definition_codec.hpp) | [json_asset_definition_codec.cpp](../../shared/core/src/json_asset_definition_codec.cpp). Versioned common JSON asset envelope; typed definition codecs live with their definition types. |
| Validation | [validation.hpp](../../shared/core/include/retroforge/core/validation.hpp), [built_in_validators.hpp](../../shared/core/include/retroforge/core/built_in_validators.hpp) | [validation.cpp](../../shared/core/src/validation.cpp), [built_in_validators.cpp](../../shared/core/src/built_in_validators.cpp). Aggregated diagnostics, profiles, object/project validator interfaces, and common metadata/dependency rules. |
| Typed asset definitions | Headers named `*_definition.hpp` in the public core include directory | Matching `*_definition.cpp` files in `src/`; includes sprite, animation, tile, map, map piece, world, item, currency, equipment, character, container, reputation, quest, progression, skill, effect, spell, recipe, and event definitions/codecs. See [API contracts](../API_CONTRACTS.md) and [data formats](../DATA_FORMATS.md) for their public details. |

The typed definitions are reusable project data, not automatically runtime instances. Runtime systems in `engine/core` consume selected definitions and maintain mutable play state separately. For example, animation definitions are shared-core data while playback is an engine responsibility.

## Main data flow

1. Callers create or deserialize an asset definition with validated common metadata.
2. `AssetRegistry` registers definitions by `AssetId`, rejects duplicate IDs, and exposes immutable-facing shared pointers. The registry is intentionally not internally synchronized; its owning subsystem is responsible for synchronization.
3. `AssetDependencyResolver` checks all registered references. A valid graph yields deterministic dependency-first order. Missing references and directed cycles are reported with context; an invalid graph does not yield a usable partial load order.
4. Object validators inspect individual definitions and project validators inspect the registry. `ValidationRunner` aggregates messages. A result with errors cannot compile; warnings are non-blocking.
5. A `ValidationProfile` can disable or change severity for an exact diagnostic code. Unconfigured diagnostics retain their validator-assigned severity. The editor profile downgrades dependency-integrity diagnostics; runtime/build profiles retain strict severities.

The registry, resolver, codec, and validation contracts are separate: parsing a definition does not register it, resolving references does not mutate the registry, and validation does not repair definitions.

## Serialization boundary

The common JSON asset envelope is documented in [DATA_FORMATS.md](../DATA_FORMATS.md). The current common codec supports envelope version 1, validates required common metadata and dependency fields, and rejects unsupported envelope versions and mismatched kinds. Unknown members are ignored for additive compatibility. It preserves the asset schema version but does not migrate schemas.

Typed definition codecs add type-specific payloads to the common asset document. Refer to the canonical data-format sections rather than treating this guide as a duplicate format specification. Concrete typed payload support varies by definition; check the matching header, codec implementation, and tests before assuming a type has a JSON codec.

## Tests and verification

Shared-core behavior is covered in the Catch2 executable configured by [tests/unit/CMakeLists.txt](../../tests/unit/CMakeLists.txt):

- [test_core_types.cpp](../../tests/unit/test_core_types.cpp) — foundational types and identifiers.
- [test_filesystem.cpp](../../tests/unit/test_filesystem.cpp) — filesystem behavior.
- [test_asset_model.cpp](../../tests/unit/test_asset_model.cpp) — metadata and registry contracts.
- [test_json_asset_definition_codec.cpp](../../tests/unit/test_json_asset_definition_codec.cpp) — common JSON envelope behavior.
- [test_asset_dependency_resolver.cpp](../../tests/unit/test_asset_dependency_resolver.cpp) — missing references, cycles, and dependency order.
- [test_validation.cpp](../../tests/unit/test_validation.cpp), [test_validation_profiles.cpp](../../tests/unit/test_validation_profiles.cpp), and [test_built_in_validators.cpp](../../tests/unit/test_built_in_validators.cpp) — runner, profiles, and built-in rules.
- Type-specific tests such as [test_sprite.cpp](../../tests/unit/test_sprite.cpp), [test_animation.cpp](../../tests/unit/test_animation.cpp), [test_tile_definition.cpp](../../tests/unit/test_tile_definition.cpp), [test_map.cpp](../../tests/unit/test_map.cpp), and [test_event_definition.cpp](../../tests/unit/test_event_definition.cpp) cover selected typed definitions.

The unit executable links Core together with Engine and EditorFramework, Catch2, nlohmann/json, and SDL3. Individual core tests are designed around core contracts; do not infer that every test in the executable is SDL-free merely because the core library itself has no SDL dependency. See the [testing guide](../TESTING_GUIDE.md) for the repository's configure/build/test commands.

## Design constraints and non-goals

- Keep SDL and editor dependencies out of shared-core public headers and target dependencies.
- Use `Result` / `Error` for reported operational failures; do not introduce global mutable services.
- Keep asset definitions distinct from mutable runtime state.
- Do not assume registry thread safety; synchronize at the owning subsystem.
- Do not assume schema migration, typed payload support, asset loading, or editor authoring exists just because a definition or codec interface exists.
- Treat canonical API and data-format docs as the detailed contract; this guide is a navigation map.

## Useful references

- [Architecture](../ARCHITECTURE.md)
- [Public API contracts](../API_CONTRACTS.md)
- [Asset data formats](../DATA_FORMATS.md)
- [Testing guide](../TESTING_GUIDE.md)
