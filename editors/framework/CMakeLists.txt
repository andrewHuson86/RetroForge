add_library(retroforge_editor_framework STATIC
    src/agent_tasks.cpp
    src/asset_duplicates.cpp
    src/asset_operations.cpp
    src/framework_identity.cpp
    src/history.cpp
    src/project.cpp
    src/session.cpp
    src/sprite_editing.cpp
    src/settings.cpp
    src/validation_workflow.cpp
    src/widgets.cpp
)
add_library(RetroForge::EditorFramework ALIAS retroforge_editor_framework)
target_include_directories(retroforge_editor_framework PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(retroforge_editor_framework PUBLIC cxx_std_20)
target_link_libraries(retroforge_editor_framework
    PUBLIC RetroForge::Core
    PRIVATE nlohmann_json::nlohmann_json
)
