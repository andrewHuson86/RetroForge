# Phase 5.1: Resource manager

Read: `pixel_art_renderer.hpp/.cpp`, `filesystem.hpp`, `identifiers.hpp`,
`result.hpp`, `tests/unit/test_window_lifecycle.cpp` (headless SDL setup).

## Build
- An engine resource manager that loads PNG images into renderer textures.
  SDL 3.4 has `SDL_LoadPNG`; raise the `find_package(SDL3 ...)` minimum to 3.4.
- Stable resource IDs, caching, and no duplicate loads.
- Reference counting and unloading.
- A missing or invalid file returns an error naming the resource and path.
- Safe shutdown in any order relative to the renderer and window.
- Keep loading separate from drawing. Leave room for audio, font and animation
  resources without implementing them.
- Show one loaded PNG in the demo, found independently of the working directory.

## Out of scope
Sprite definitions (5.2), animation, asynchronous loading, hot reload.

## Done when
Repeated requests do not reload, missing resources report errors, resources are
released, headless tests pass in Debug and Release, and docs are updated.
