add_library(retroforge_engine STATIC
    src/engine_identity.cpp
    src/window_system.cpp
    src/frame_clock.cpp
    src/input.cpp
    src/input_system.cpp
    src/player_manager.cpp
    src/camera.cpp
    src/ui.cpp
    src/inventory_ui.cpp
    src/menus.cpp
    src/pixel_art_renderer.cpp
    src/resource_manager.cpp
    src/sprite.cpp
    src/animation.cpp
    src/entity_manager.cpp
    src/component_manager.cpp
    src/components.cpp
    src/collision.cpp
    src/movement.cpp
    src/tile.cpp
    src/map.cpp
    src/world.cpp
    src/item.cpp
    src/inventory.cpp
    src/inventory_codec.cpp
    src/currency.cpp
    src/equipment.cpp
    src/equipment_codec.cpp
    src/character.cpp
    src/interaction.cpp
    src/container.cpp
    src/reputation.cpp
    src/quest.cpp
    src/progression.cpp
    src/skills.cpp
    src/effects.cpp
    src/spells.cpp
    src/item_use.cpp
    src/crafting.cpp
    src/event_interpreter.cpp
    src/event_actions.cpp
    src/trigger_system.cpp
    src/dialogue.cpp
    src/sequence.cpp
    src/audio.cpp
    src/sdl_audio_backend.cpp
    src/synth.cpp
    src/sequencer.cpp
    src/audio_effects.cpp
    src/game_audio.cpp
    src/save_game.cpp
)
add_library(RetroForge::Engine ALIAS retroforge_engine)

target_include_directories(retroforge_engine PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_compile_features(retroforge_engine PUBLIC cxx_std_20)
target_link_libraries(retroforge_engine
    PUBLIC RetroForge::Core
    PRIVATE SDL3::SDL3 nlohmann_json::nlohmann_json
)
