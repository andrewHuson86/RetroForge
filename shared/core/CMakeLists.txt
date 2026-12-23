add_library(retroforge_core STATIC
    src/version.cpp
    src/identifiers.cpp
    src/filesystem.cpp
    src/asset_model.cpp
    src/asset_registry.cpp
)
add_library(RetroForge::Core ALIAS retroforge_core)
target_include_directories(retroforge_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_compile_features(retroforge_core PUBLIC cxx_std_20)
