if(NOT RETROFORGE_FETCH_CATCH2)
    message(FATAL_ERROR "Tests require Catch2; enable RETROFORGE_FETCH_CATCH2 or disable RETROFORGE_BUILD_TESTS.")
endif()

add_executable(retroforge_tests
    test_project_foundation.cpp
    test_core_types.cpp
    test_filesystem.cpp
    test_asset_model.cpp
    test_json_asset_definition_codec.cpp
    test_asset_dependency_resolver.cpp
    test_validation.cpp
    test_validation_profiles.cpp
    test_built_in_validators.cpp
    test_window_system.cpp
    test_pixel_art_renderer.cpp
    test_input_and_timing.cpp
    test_input_system.cpp
    test_player_manager.cpp
    test_camera.cpp
    test_ui.cpp
    test_window_lifecycle.cpp
    test_resource_manager.cpp
    test_sprite.cpp
    test_animation.cpp
    test_animation_controller.cpp
    test_entity_manager.cpp
    test_component_manager.cpp
    test_collision.cpp
    test_movement.cpp
    test_tile_definition.cpp
    test_map.cpp
    test_map_piece_definition.cpp
    test_world.cpp
    test_item.cpp
    test_inventory.cpp
    test_currency.cpp
    test_equipment.cpp
    test_equipment_runtime.cpp
    test_character.cpp
    test_interaction.cpp
    test_container.cpp
    test_reputation.cpp
    test_quest.cpp
    test_progression.cpp
    test_skills.cpp
    test_effects.cpp
    test_spells.cpp
    test_use.cpp
    test_crafting.cpp
    test_trigger_system.cpp
    test_event_definition.cpp
    test_event_interpreter.cpp
    test_gameplay_integration.cpp
)
target_compile_definitions(retroforge_tests PRIVATE
    RETROFORGE_SAMPLES_DIR="${PROJECT_SOURCE_DIR}/samples")
target_compile_features(retroforge_tests PRIVATE cxx_std_20)
target_link_libraries(retroforge_tests PRIVATE
    RetroForge::Core
    RetroForge::Engine
    RetroForge::EditorFramework
    Catch2::Catch2WithMain
    nlohmann_json::nlohmann_json
    SDL3::SDL3
)
include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(retroforge_tests)
