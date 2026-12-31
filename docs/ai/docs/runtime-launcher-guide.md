# Runtime Launcher Guide

## Purpose and scope

The current runtime launcher is the `retroforge_runtime` executable. Its entry point is [`runtime/game_launcher/src/main.cpp`](../../../runtime/game_launcher/src/main.cpp). It is an interactive demonstration and runtime smoke-test application that composes selected Engine and Core APIs.

It is not a general-purpose game-project launcher. The current implementation does not discover or open a project, import a complete project asset registry, build a distributable package, or persist save data. Do not infer those capabilities from the presence of sample definitions or runtime assets.

## Build target and runtime assets

The root [`CMakeLists.txt`](../../../CMakeLists.txt) adds `runtime/game_launcher`. Its [target configuration](../../../runtime/game_launcher/CMakeLists.txt) creates the `retroforge_runtime` executable from `src/main.cpp`, requires C++20, and links `RetroForge::Core` and `RetroForge::Engine`. It does not link the editor framework.

The same CMake file defines `retroforge_runtime_assets`, which copies the launcher's `assets/` directory beside the executable on each build. The launcher resolves that directory from `engine::executable_directory()`, not from the process's current working directory. The files currently consumed by the entry point are:

- `assets/demo_sprite.png` and `assets/demo_sheet.png`, loaded through `ResourceManager::load_texture`.
- `assets/demo_ui.json`, read as text and parsed for UI screens and menu settings.

This is a small demo-asset deployment step, not a general asset compiler or project packaging system. See [DATA_FORMATS.md](../../DATA_FORMATS.md) for the authoritative serialized asset contracts; the launcher does not load the sample JSON catalog as a project.

## Startup and composition

The entry point initializes the runtime in this order:

1. Initialize `WindowSystem`.
2. Initialize `PixelArtRenderer` with a 320 × 180 logical canvas and integer scaling.
3. Initialize `ResourceManager`, locate the executable directory, and load the two demo PNG textures.
4. Construct sprite and animation definitions in memory. These definitions receive generated IDs and are not deserialized from the sample asset files.
5. Read and parse `demo_ui.json`; load its screens into `Ui` and its settings into `StandardMenus`.
6. Build the demonstration inventory, equipment layout, character, and chest in an in-memory `AssetRegistry`. The `DemoBag` helper creates definitions and runtime objects directly; this is not a project registry load.
7. Compose `EffectStore`, `ProgressionStore`, `SkillStore`, `SpellStore`, `ItemUser`, and `InventoryUi` around the demo registry and hero.
8. Set up input, fixed-step timing, entities, components, collision, and movement. Initialize audio separately; audio initialization failure is reported but does not prevent the rest of the demo from running.

Initialization failures are reported to standard error and return a non-zero exit code. Some early failure paths occur after earlier subsystems have initialized; the normal loop exit explicitly shuts down audio, resources, renderer, and window in that order.

## Demonstration loop

The main loop polls window and gamepad events, advances a fixed-step clock, updates gameplay or UI, queues drawing commands, and presents the frame.

### Input and window controls

The startup message describes the primary controls:

- **WASD or arrow keys:** move the player.
- **F11:** toggle fullscreen.
- **M or gamepad Start:** open or toggle the menu when the menu is not locked.
- **T:** start or stop the optional test tone.
- **Escape, gamepad Back, or closing the window:** exit the running demo (Escape/Back are handled through the gameplay cancel action when the UI is closed).

The keyboard is assigned to one input player. Connected gamepads are assigned to that same player. Losing window focus releases held input. Switching between gameplay and menu input contexts also synchronizes the input context so held controls do not carry across the transition.

### Scene and rendering

The demo draws a 320 × 180 logical scene with colored background/ground/panels, a block obstacle, a player sprite, and several sprite examples. The examples exercise source rectangles, mirroring, vertical flipping, scaling, and a two-frame animation. The player is an entity with transform, collider, and movement components; the movement and collision systems update it on fixed steps.

The scene's sprite definitions and animation are assembled in memory. The PNG files supply texture pixels; they are not evidence that the launcher deserializes the corresponding sprite/animation sample JSON definitions.

### UI, inventory, and menus

The launcher parses `demo_ui.json` using `parse_ui_screens` and `parse_menu_settings`. The document supplies screen layouts for the title, pause, game-over, settings, credits, save/load, inventory, item actions, equipment, and storage flows. The launcher loads these screens into the game-facing `Ui`, configures `StandardMenus`, and supplies image lookups for the `flag` and animated `blink` UI images.

The inventory demonstration is built at startup from in-memory item, equipment, character, effect, and container definitions. It exercises item use/equip/drop/transfer UI and a chest-backed storage screen.

The save-slot vector and save counter are local variables in `main`. The current save action updates an in-memory slot label; the load/continue paths do not restore a persisted game state. These menu screens demonstrate UI flow, not a durable save-game implementation.

### Audio

Audio is optional in the demo. If `AudioSystem::initialize` fails, the launcher logs the error and continues. The `T` key submits the start/stop test-tone commands; this is a small audio smoke test, not a content-driven music or sound asset pipeline.

## Running the launcher

The repository [Testing Guide](../../TESTING_GUIDE.md) documents the supported Windows/MSVC configure, build, and CTest commands. After building the Debug configuration, its example launch path is:

```powershell
.\\build\\runtime\\game_launcher\\Debug\\retroforge_runtime.exe
```

The precise output directory can vary by generator. Run the executable on a desktop to exercise the SDL window, rendering, input, menu, and optional audio paths; close the window to check orderly shutdown. Headless unit tests do not replace this interactive runtime smoke test.

The launcher is not listed as a separate unit-test executable. The unit suite is configured in [`tests/unit/CMakeLists.txt`](../../../tests/unit/CMakeLists.txt); see the [Unit-Test Index](unit-test-index.md) for focused test-source navigation. The launcher itself should be validated using the runtime instructions in the Testing Guide.

## Boundaries and maintenance

- Keep the executable composition documented here grounded in `runtime/game_launcher/src/main.cpp` and its CMake target.
- Keep asset deployment claims grounded in `runtime/game_launcher/CMakeLists.txt`; copying the demo asset directory is not a general importer or packager.
- Distinguish runtime objects and generated in-memory definitions from serialized project asset definitions.
- Do not describe the demo's in-memory save-slot labels as persistent save/load support.
- When the launcher changes, update this guide and the relevant runtime smoke-test instructions in the canonical Testing Guide through the appropriate engineering task. This parallel documentation workstream does not edit that canonical file.
