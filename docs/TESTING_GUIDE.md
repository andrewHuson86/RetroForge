# Testing Guide

## Prerequisites
- Windows 10/11, 64-bit.
- Visual Studio 2022 with the Desktop development with C++ workload.
- CMake 3.25 or newer.
- Network access for the initial Catch2 and nlohmann/json FetchContent downloads (unless nlohmann/json is supplied by the system).

## Configure, build, and test
From the repository root, run:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
ctest --preset debug
cmake --build --preset release
ctest --preset release
```

Run the minimal runtime (the precise output directory can vary by generator):

```powershell
.\build\runtime\game_launcher\Debug\retroforge_runtime.exe
```

The runtime should print its product identity and version, then exit successfully.

## Runtime-only / offline configuration
To avoid downloading Catch2, disable tests:

```powershell
cmake -S . -B build-runtime -G "Visual Studio 17 2022" -A x64 -DRETROFORGE_BUILD_TESTS=OFF
cmake --build build-runtime --config Debug
```

The initial tests check the version API and verify separate engine and editor
framework library identities. They validate project wiring, not game functionality.

## Using a system nlohmann/json package

By default, CMake fetches the pinned nlohmann/json 3.12.0 dependency. If a
compatible package (3.11 or newer) is already installed and available through
CMake package discovery, configure with:

```powershell
cmake --preset windows-msvc -DRETROFORGE_FETCH_NLOHMANN_JSON=OFF
```
