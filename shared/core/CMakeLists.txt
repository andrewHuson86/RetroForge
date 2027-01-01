add_library(retroforge_core STATIC
    src/version.cpp
    src/identifiers.cpp
    src/filesystem.cpp
    src/asset_model.cpp
    src/asset_registry.cpp
    src/asset_dependency_resolver.cpp
    src/json_asset_definition_codec.cpp
    src/validation.cpp
    src/built_in_validators.cpp
    src/texture_definition.cpp
    src/sprite_definition.cpp
    src/animation_definition.cpp
    src/tile_definition.cpp
    src/map_definition.cpp
    src/map_piece_definition.cpp
    src/world_definition.cpp
    src/item_definition.cpp
    src/currency_definition.cpp
    src/equipment_definition.cpp
    src/character_definition.cpp
    src/container_definition.cpp
    src/reputation_definition.cpp
    src/quest_definition.cpp
    src/progression_definition.cpp
    src/skill_definition.cpp
    src/effect_definition.cpp
    src/spell_definition.cpp
    src/recipe_definition.cpp
    src/event_definition.cpp
    src/event_codec.cpp
    src/dialogue_definition.cpp
    src/sequence_definition.cpp
    src/synth_definition.cpp
    src/music_definition.cpp
)
add_library(RetroForge::Core ALIAS retroforge_core)

target_include_directories(retroforge_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_compile_features(retroforge_core PUBLIC cxx_std_20)
target_link_libraries(retroforge_core PRIVATE nlohmann_json::nlohmann_json)
