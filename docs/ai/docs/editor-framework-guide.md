# Editor Framework Guide

## Scope and maturity

The editor framework is currently a minimal foundation library, not a usable editor application or authoring workflow. Its implemented public surface consists of one identity function. This guide intentionally describes only that verified foundation; it does not imply that project browsing, asset editing, inspectors, panels, document models, serialization workflows, or a GUI are implemented.

## Current target and dependency

The root [CMakeLists.txt](../../../CMakeLists.txt) adds `editors/framework` as part of the project. The framework's [CMake target](../../../editors/framework/CMakeLists.txt) builds the static library `retroforge_editor_framework`, with the alias `RetroForge::EditorFramework`.

The target:
- Exposes `editors/framework/include` as a public build-interface include directory.
- Requires C++20.
- Links publicly to `RetroForge::Core`.
- Does not declare an SDL dependency or an editor executable.

The public dependency on Core is the only dependency declared by this target. Do not infer a wider editor-to-engine or editor-to-runtime integration from the project-level build.

## Public interface

The only current public header is [framework_identity.hpp](../../../editors/framework/include/retroforge/editor/framework_identity.hpp). It declares:

```cpp
namespace retroforge::editor {
[[nodiscard]] std::string_view framework_identity() noexcept;
}
```

The function returns the constant string view `"RetroForge Editor Framework"`, as implemented in [framework_identity.cpp](../../../editors/framework/src/framework_identity.cpp). It is a library identity marker, not an editor service or capability API.

## Implementation footprint

The framework currently contains one implementation translation unit and one public header:

- `editors/framework/include/retroforge/editor/framework_identity.hpp`
- `editors/framework/src/framework_identity.cpp`

There are no additional framework modules or application entry points in this target. No editor UI, document/project model, asset browser, property inspector, command system, undo/redo, import/export, or editor-specific persistence layer is established by this implementation.

## Test evidence

The existing [project foundation test](../../../tests/unit/test_project_foundation.cpp) checks that calling `retroforge::editor::framework_identity()` returns the expected identity string. The test is included in the shared `retroforge_tests` executable configured by [tests/unit/CMakeLists.txt](../../../tests/unit/CMakeLists.txt).

The unit-test target links `RetroForge::EditorFramework`, so this test also exercises the framework library's link integration. It does not validate any editor workflow or GUI behavior; no dedicated editor-framework test suite is currently registered.

## Practical integration

A consumer built within the project can link `RetroForge::EditorFramework` and include `<retroforge/editor/framework_identity.hpp>`. Beyond that identity API, there is no implemented editor-facing contract to integrate against today.

For current shared asset, validation, and engine contracts, refer to the existing [shared-core guide](shared-core-guide.md), [engine-core subsystem map](engine-core-subsystem-map.md), and canonical [API contracts](../../../docs/API_CONTRACTS.md) and [data formats](../../../docs/DATA_FORMATS.md). Those contracts should not be interpreted as proof that an editor authoring workflow consumes them.

## Boundaries and follow-up

The current foundation is deliberately small. Future editor work should define and verify concrete responsibilities and public interfaces before documentation describes them as available. In particular, distinguish any future authoring model and UI from the existing shared-core asset definitions, codecs, and validation facilities. This guide should be expanded only when those capabilities are implemented and covered by source and tests.
