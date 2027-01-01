# Third-Party Licenses

| Dependency | Purpose | License | Integration |
|---|---|---|---|
| Catch2 v3.8.1 | Unit-test framework only | Boost Software License 1.0 | CMake FetchContent; not linked into runtime libraries |
| nlohmann/json v3.12.0 | JSON asset metadata serialization | MIT License | CMake FetchContent or compatible installed package |
| SDL3 v3.4.22 | Window creation, event handling, and 2D rendering | zlib License | CMake FetchContent by default; static library linked by the engine |

SDL3's zlib license permits use in commercial and open-source applications,
subject to retaining its copyright and license notice. The SDL source
distribution fetched by CMake contains the complete license text.

Dear ImGui is used only by the editor application:

| Dependency | Purpose | License | Integration |
|---|---|---|---|
| Dear ImGui v1.92.9b (docking branch) | Editor user interface | MIT License | CMake FetchContent; static library linked by `retroforge_editor` |

Dear ImGui's MIT license requires retaining its copyright and license notice;
the fetched source contains the full text in `LICENSE.txt`.
