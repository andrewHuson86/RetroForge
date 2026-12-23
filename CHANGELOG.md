# Changelog

## 0.1.0 — Foundation in progress
- Established the initial C++20 CMake project structure and target boundaries.
- Added a minimal runtime executable and foundation tests.


## 0.1.0 — Phase 4.1 window and rendering foundation
- Integrated SDL3 as the engine's windowing and 2D rendering dependency.
- Added RAII-managed window/renderer lifecycle, resize and quit events, and a
  minimal clear/present operation.
- Updated the runtime launcher to exercise the SDL window loop.
