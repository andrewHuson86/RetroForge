add_executable(retroforge_runtime src/main.cpp)
target_compile_features(retroforge_runtime PRIVATE cxx_std_20)
target_link_libraries(retroforge_runtime PRIVATE RetroForge::Core RetroForge::Engine)

# Copied on every build so that an edited asset is picked up without a relink.
add_custom_target(retroforge_runtime_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:retroforge_runtime>/assets
    VERBATIM
)
add_dependencies(retroforge_runtime retroforge_runtime_assets)
