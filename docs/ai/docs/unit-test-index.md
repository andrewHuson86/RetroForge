# Unit-Test Index

## Purpose and scope

The repository's current unit-test suite is built as one Catch2 executable, `retroforge_tests`, from the source files registered in [`tests/unit/CMakeLists.txt`](../../../tests/unit/CMakeLists.txt). CMake uses `catch_discover_tests(retroforge_tests)` to expose individual Catch2 test cases to CTest. The files below are grouped by the main area they exercise; a file may cover more than one concern.

This is a navigation index, not a claim that every feature is complete or that every test is isolated from platform dependencies. Use the test source and canonical API/architecture documentation for exact behavior.

## Test-source index

| Area | Test source | Main coverage |
|---|---|---|
| Foundation and shared core | [test_project_foundation.cpp](../../../tests/unit/test_project_foundation.cpp) | Project version, library identity, and target separation. |
| Foundation and shared core | [test_core_types.cpp](../../../tests/unit/test_core_types.cpp) | IDs, result/error types, vectors, rectangles, and bounds. |
| Foundation and shared core | [test_filesystem.cpp](../../../tests/unit/test_filesystem.cpp) | Text I/O, missing-file errors, atomic writes, directory enumeration, and path containment. |
| Foundation and shared core | [test_asset_model.cpp](../../../tests/unit/test_asset_model.cpp) | Asset metadata, dependency references, registry lookup, and duplicate/invalid definitions. |
| Foundation and shared core | [test_json_asset_definition_codec.cpp](../../../tests/unit/test_json_asset_definition_codec.cpp) | Common JSON asset envelope serialization, metadata, versions, and malformed input handling. |
| Foundation and shared core | [test_asset_dependency_resolver.cpp](../../../tests/unit/test_asset_dependency_resolver.cpp) | Dependency ordering, deterministic resolution, missing references, and cycles. |
| Validation | [test_validation.cpp](../../../tests/unit/test_validation.cpp) | Validation results, severity, aggregation, object validators, and project validation. |
| Validation | [test_validation_profiles.cpp](../../../tests/unit/test_validation_profiles.cpp) | Rule enablement, severity overrides, and editor/build/runtime validation profiles. |
| Validation | [test_built_in_validators.cpp](../../../tests/unit/test_built_in_validators.cpp) | Metadata and dependency-graph validator behavior. |
| Platform, input, and players | [test_window_system.cpp](../../../tests/unit/test_window_system.cpp) | Window-system lifecycle and gamepad/window input integration. |
| Platform, input, and players | [test_window_lifecycle.cpp](../../../tests/unit/test_window_lifecycle.cpp) | Window and renderer lifecycle/shutdown behavior. |
| Platform, input, and players | [test_input_and_timing.cpp](../../../tests/unit/test_input_and_timing.cpp) | Fixed-step clock behavior and input-state edge cases. |
| Platform, input, and players | [test_input_system.cpp](../../../tests/unit/test_input_system.cpp) | Keyboard/gamepad mapping, profiles, contexts, device removal, and player assignment. |
| Platform, input, and players | [test_player_manager.cpp](../../../tests/unit/test_player_manager.cpp) | Player/character assignment, switching, joining/leaving, and follower behavior. |
| Camera and presentation | [test_camera.cpp](../../../tests/unit/test_camera.cpp) | Camera following, transitions, split-screen, and layout configuration. |
| Camera and presentation | [test_pixel_art_renderer.cpp](../../../tests/unit/test_pixel_art_renderer.cpp) | Integer/fractional pixel scaling and letterboxing. |
| Rendering and resources | [test_resource_manager.cpp](../../../tests/unit/test_resource_manager.cpp) | Texture reuse, reference counting, resource errors, and shutdown order. |
| Rendering and resources | [test_sprite.cpp](../../../tests/unit/test_sprite.cpp) | Sprite source regions, sizing/origin/flip behavior, validation, JSON round-trips, and rendered-pixel checks. |
| Rendering and resources | [test_animation.cpp](../../../tests/unit/test_animation.cpp) | Animation definition round-trips and malformed/invalid definition handling. |
| Rendering and resources | [test_animation_controller.cpp](../../../tests/unit/test_animation_controller.cpp) | Frame timing, direction, completion, pause/stop/restart, and elapsed-time bounds. |
| Entities and movement | [test_entity_manager.cpp](../../../tests/unit/test_entity_manager.cpp) | Entity creation, lookup, update order, lifecycle, and deferred mutation. |
| Entities and movement | [test_component_manager.cpp](../../../tests/unit/test_component_manager.cpp) | Component attachment/removal, validation, cleanup, and update behavior. |
| Entities and movement | [test_collision.cpp](../../../tests/unit/test_collision.cpp) | Collision pairs/events, filtering, inactive entities, and unusable colliders. |
| Entities and movement | [test_movement.cpp](../../../tests/unit/test_movement.cpp) | Direction, speed, acceleration, deceleration, and collision-constrained movement. |
| World and map | [test_tile_definition.cpp](../../../tests/unit/test_tile_definition.cpp) | Tile definition data and validation. |
| World and map | [test_map.cpp](../../../tests/unit/test_map.cpp) | Map serialization, validation, tile references, and collision integration. |
| World and map | [test_map_piece_definition.cpp](../../../tests/unit/test_map_piece_definition.cpp) | Map-piece definition data and validation. |
| World and map | [test_world.cpp](../../../tests/unit/test_world.cpp) | World composition and runtime world behavior. |
| UI and menus | [test_ui.cpp](../../../tests/unit/test_ui.cpp) | Game-facing UI elements, layout, and interaction behavior. |
| UI and menus | [test_inventory_ui.cpp](../../../tests/unit/test_inventory_ui.cpp) | Inventory/equipment screens, item actions, and rejected operations. |
| UI and menus | [test_menus.cpp](../../../tests/unit/test_menus.cpp) | Title, save/load, pause, game-over, and settings menu flows. |
| Items and inventory | [test_item.cpp](../../../tests/unit/test_item.cpp) | Item definition serialization, validation, lookup, and references. |
| Items and inventory | [test_inventory.cpp](../../../tests/unit/test_inventory.cpp) | Inventory capacity, add/remove, stack split/merge, and transfers. |
| Items and inventory | [test_currency.cpp](../../../tests/unit/test_currency.cpp) | Currency definitions and runtime currency operations. |
| Items and inventory | [test_equipment.cpp](../../../tests/unit/test_equipment.cpp) | Equipment definitions, layouts, codecs, and validation. |
| Items and inventory | [test_equipment_runtime.cpp](../../../tests/unit/test_equipment_runtime.cpp) | Equip/unequip/swap, slot requirements, stack movement, and transfer safety. |
| Items and inventory | [test_container.cpp](../../../tests/unit/test_container.cpp) | Container access, locks, item transfers, persistence, and interaction. |
| Items and inventory | [test_use.cpp](../../../tests/unit/test_use.cpp) | Item-use definitions and runtime use behavior. |
| Characters and interactions | [test_character.cpp](../../../tests/unit/test_character.cpp) | Character creation, runtime statistics, controllers, and save/restore. |
| Characters and interactions | [test_interaction.cpp](../../../tests/unit/test_interaction.cpp) | Interaction range, direction, availability, prompts, and restrictions. |
| Progression and abilities | [test_reputation.cpp](../../../tests/unit/test_reputation.cpp) | Reputation definitions, serialization, clamping, levels, and requirements. |
| Progression and abilities | [test_quest.cpp](../../../tests/unit/test_quest.cpp) | Quest definitions, prerequisites, availability, objectives, steps, and transitions. |
| Progression and abilities | [test_progression.cpp](../../../tests/unit/test_progression.cpp) | Thresholds, level changes, notifications, rewards, and persistence. |
| Progression and abilities | [test_skills.cpp](../../../tests/unit/test_skills.cpp) | Skill-tree validation, definitions, learning, persistence, and notifications. |
| Progression and abilities | [test_effects.cpp](../../../tests/unit/test_effects.cpp) | Effect definitions and runtime effect application/expiration. |
| Progression and abilities | [test_spells.cpp](../../../tests/unit/test_spells.cpp) | Spell costs, cooldowns, temporary access, requirements, and targets. |
| Progression and abilities | [test_crafting.cpp](../../../tests/unit/test_crafting.cpp) | Crafting definitions, requirements, resource consumption, and results. |
| Events and triggers | [test_event_definition.cpp](../../../tests/unit/test_event_definition.cpp) | Event/trigger asset round-trips, conditions, action parameters, and validation. |
| Events and triggers | [test_event_interpreter.cpp](../../../tests/unit/test_event_interpreter.cpp) | Event actions, branches, variables, delays, chaining, cancellation, and failure handling. |
| Events and triggers | [test_trigger_system.cpp](../../../tests/unit/test_trigger_system.cpp) | Trigger conditions, activation, and event dispatch. |
| Editor framework | [test_editor_framework.cpp](../../../tests/unit/test_editor_framework.cpp) | Project opening, metadata edits, save, undo/redo, external-file conflict protection, load issues, failed-open behavior, and settings round-trips. |
| Editor asset operations | [test_asset_operations.cpp](../../../tests/unit/test_asset_operations.cpp) | Asset reads/queries/dependency resolution, create/update, path and identity safety, validation, repair, and unsupported operations. |
| Agent task framework | [test_agent_tasks.cpp](../../../tests/unit/test_agent_tasks.cpp) | Task schema/parser agreement, dependency graph/order, status transitions, blockers, evidence, retries/revisions, downstream impact, and asset tracing. |
| Agent prompts and capability registry | [test_capability_registry.cpp](../../../tests/unit/test_capability_registry.cpp) | Registry agreement with codecs, validators, dependency roles, diagnostic codes, and listed feature metadata. |
| Agent prompts and capability registry | [test_agent_prompts.cpp](../../../tests/unit/test_agent_prompts.cpp) | Role-prompt completeness and parsing of embedded task and asset examples. |
| Editor validation workflow | [test_validation_workflow.cpp](../../../tests/unit/test_validation_workflow.cpp) | Task-output/project checks, incomplete/failed reports, revision findings, history, and downstream revalidation. |
| Editor widgets | [test_editor_widgets.cpp](../../../tests/unit/test_editor_widgets.cpp) | Asset choices/references, JSON value and color editing, invalid edits, animation playback, and diagnostic consistency. |
| Cross-system integration | [test_gameplay_integration.cpp](../../../tests/unit/test_gameplay_integration.cpp) | Combined event, quest, trigger, reputation, reward, and save/restore scenarios. |

## Build and run

The root [CMakeLists.txt](../../../CMakeLists.txt) enables tests by default with `RETROFORGE_BUILD_TESTS=ON`. The unit-test target requires Catch2; when `RETROFORGE_FETCH_CATCH2` is enabled, dependency setup fetches it. The target also links the Core, Engine, and EditorFramework libraries, Catch2, nlohmann/json, and SDL3.

The repository's [CMake presets](../../../CMakePresets.json) define the Windows MSVC configure preset and Debug/Release build and test presets. From the repository root, the preset workflow is:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
ctest --preset debug
cmake --build --preset release
ctest --preset release
```

CTest discovers individual Catch2 cases at build time through `catch_discover_tests`; the test executable is not split into one executable per source file. For the full supported setup and dependency details, see the [testing guide](../../TESTING_GUIDE.md).

## How to use this index

- Start with the test source closest to the subsystem under investigation.
- Read the assertions and setup in that source before treating the coverage summary as a complete contract.
- For a cross-subsystem regression, check [test_gameplay_integration.cpp](../../../tests/unit/test_gameplay_integration.cpp) in addition to focused tests.
- Test presence proves that a scenario is exercised by the current suite; it does not by itself prove complete feature support or replace API/data-format documentation.
- This index reflects the current explicit source list in `tests/unit/CMakeLists.txt`. Update it when that list or the test responsibilities change.
