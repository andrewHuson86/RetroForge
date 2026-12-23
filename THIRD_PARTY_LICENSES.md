# Third-Party Licenses

| Dependency | Purpose | License | Integration |
|---|---|---|---|
| Catch2 v3.8.1 | Unit-test framework only | Boost Software License 1.0 | CMake FetchContent; not linked into runtime libraries |
| nlohmann/json v3.12.0 | JSON asset metadata serialization | MIT License | CMake FetchContent or compatible installed package |
| SDL3 v3.2.10 | Window creation, event handling, and 2D rendering | zlib License | CMake FetchContent by default; static library linked by the engine |

SDL3's zlib license permits use in commercial and open-source applications,
subject to retaining its copyright and license notice. The SDL source
distribution fetched by CMake contains the complete license text.
