add_executable(retroforge_runtime src/main.cpp)
target_compile_features(retroforge_runtime PRIVATE cxx_std_20)
target_link_libraries(retroforge_runtime PRIVATE RetroForge::Core RetroForge::Engine)
