cmake_minimum_required(VERSION 3.25)
project(RetroForge VERSION 0.1.0 LANGUAGES CXX)

option(RETROFORGE_BUILD_TESTS "Build RetroForge tests" ON)
option(RETROFORGE_BUILD_EDITOR "Build the editor application (downloads Dear ImGui)" ON)
option(RETROFORGE_FETCH_CATCH2 "Download Catch2 when tests are enabled" ON)
option(RETROFORGE_FETCH_NLOHMANN_JSON "Download nlohmann/json when not provided by the system" ON)
option(RETROFORGE_FETCH_SDL3 "Download SDL3 when not provided by the system" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/Dependencies.cmake)

add_subdirectory(shared/core)
add_subdirectory(engine/core)
add_subdirectory(editors/framework)
add_subdirectory(runtime/game_launcher)

if(RETROFORGE_BUILD_EDITOR)
    add_subdirectory(editors/app)
endif()

if(RETROFORGE_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(tests/unit)
endif()
