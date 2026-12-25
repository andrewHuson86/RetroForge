# Testing Guide

## Prerequisites
- Windows 10/11, 64-bit.
- Visual Studio 2026 with the Desktop development with C++ workload.
- CMake 4.2 or newer for the `windows-msvc` preset (Visual Studio 2026 generator).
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

The runtime should print its product identity and version, open its pixel-art demonstration window, and exit successfully after the window is closed.

## Runtime-only / offline configuration
To avoid downloading Catch2, disable tests:

```powershell
cmake -S . -B build-runtime -G "Visual Studio 18 2026" -A x64 -DRETROFORGE_BUILD_TESTS=OFF
cmake --build build-runtime --config Debug
```

The unit suite covers shared core utilities, asset data and serialization,
dependency resolution, validation, window-system contracts, and SDL-independent
pixel-art presentation behavior. Interactive SDL window and rendering behavior
is verified separately by launching the runtime smoke-test application.

## Using a system nlohmann/json package

By default, CMake fetches the pinned nlohmann/json 3.12.0 dependency. If a
compatible package (3.11 or newer) is already installed and available through
CMake package discovery, configure with:

```powershell
cmake --preset windows-msvc -DRETROFORGE_FETCH_NLOHMANN_JSON=OFF
```


## SDL3 window-system checks (Phase 4.1)

The default configuration fetches the pinned SDL3 v3.4.22 source and builds
the static SDL library. To use an installed SDL3 CMake package (version 3.4
or newer), configure with:

```powershell
cmake --preset windows-msvc -DRETROFORGE_FETCH_SDL3=OFF
```

The unit tests cover pre-initialization behavior, invalid window
configuration, and render-call error handling without requiring a display.
The runtime executable is the interactive smoke test: launch it on a desktop,
confirm that the window appears and renders the demonstration scene, then close it to verify orderly
shutdown. Headless CI environments may not be able to run this interactive
smoke test.


## Pixel-art renderer checks (Phase 4.2)

The unit suite covers the pure presentation-rectangle calculation, including
integer scaling, letterboxing, optional fractional scaling, smaller-than-logical
outputs, and invalid dimensions. It also verifies renderer pre-initialization
contracts without requiring a desktop display.

Run the runtime launcher for the interactive rendering smoke test. It should
show a 320 × 180 logical scene containing layered colored rectangles and a
transparent test sprite. Resize the window to several aspect ratios and sizes:
the scene should remain proportionate, pixel edges should stay sharp, and
unused space should appear as black letterboxing. Confirm the window still
closes normally. The runtime uses a generated in-memory test texture; loading
image files and persistent sprite assets are deferred to Phase 5.


## Input and timing checks (Phase 4.3)

Launch the runtime and confirm:
- WASD and the arrow keys move the sprite, including diagonally.
- The sprite stops at the edges of the 320 x 180 canvas.
- Holding a key, Alt+Tabbing away, releasing it and returning leaves no movement.
- Escape closes the window.
- F11 enters fullscreen and F11 again leaves it. The scene stays proportionate
  in both, and movement still works.

## Resource checks (Phase 5.1)

Launch the runtime from a directory other than the build output. The sprite,
loaded from `assets/demo_sprite.png` beside the executable, must appear.

## Sprite checks (Phase 5.2)

`test_sprite.cpp` reads back rendered pixels with the software renderer. In the
runtime, along the ground from left to right, confirm: an arrow pointing right,
an arrow pointing left, an upright red flag, the same flag upside down (hanging
below the ground line), and a large flag. The panel behind must show through
transparent areas, and the large checkered sprite still moves and stays on screen.

## Movement checks (Phase 8.2)

`test_movement.cpp` runs headlessly, including the Phase 8.3 modes, which the
demo does not use. In the runtime, on Windows, check:
- The player accelerates and stops smoothly; diagonals are not faster.
- It stops at all four screen edges and at the grey block, and slides along them
  when moving diagonally.
