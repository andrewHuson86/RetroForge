# RetroForge
AI sessions: start with `AGENTS.md`, which also holds the generic chat prompt.

AI-assisted game content production: see [`docs/ai/`](docs/ai/README.md) for the agent workflow, asset production guidance, task contract and validation principles.

PROJECT MASTER SPECIFICATION
Modular 16-Bit 2D Game Development System
Working project name: RetroForge
Primary language: C++20
Initial target platform: Windows 10/11, 64-bit
Visual style: 16-bit pixel-art games
Primary development approach: Modular, data-driven architecture with AI-assisted implementation
Build system: CMake
Distribution target: Standalone Windows executable
________________________________________
PART I — PROJECT OVERVIEW
1. Project purpose
RetroForge is a modular 2D game development system designed to create complete 16-bit-style video games without requiring developers to write individual game mechanics from scratch.
The system will consist of:
1.	A reusable C++ game engine.
2.	A collection of independent development and editing tools.
3.	A standardized game data and asset format.
4.	A game project management system.
5.	A game validation and compilation system.
6.	A packaging system that produces standalone Windows executables.
The system must support multiple genres and gameplay styles, including:
•	Top-down action adventure.
•	Role-playing games.
•	Turn-based RPGs.
•	Real-time RPGs.
•	Exploration and puzzle games.
•	Games with multiple controllable characters.
•	Games with split-screen multiplayer.
The initial reference style is a 16-bit top-down action adventure similar in general presentation to The Legend of Zelda: A Link to the Past. This is a visual and gameplay reference only. The engine must not depend on that game's assets, proprietary code, or specific mechanics.
The system must be designed so that entirely different games can be created using the same underlying engine.
2. Fundamental design principles
2.1 Modular architecture
Each major subsystem must be independently developed, tested, and maintained.
The engine must not depend on the editor applications.
The editors must not implement their own versions of engine functionality.
Both must use shared data structures and file-format definitions.
2.2 Data-driven game design
Game-specific information should be stored in external data files rather than hardcoded into the engine.
Examples include:
•	Item characteristics.
•	Weapon damage.
•	Armor protection.
•	Character statistics.
•	Movement speeds.
•	Animation frame durations.
•	Map dimensions.
•	Collision properties.
•	Chest contents.
•	Inventory limits.
•	Event conditions.
•	Event actions.
•	Dialogue.
•	Game rules.
•	Multiplayer requirements.
An editor should allow these values to be configured without requiring C++ modifications.
2.3 Reusable functionality
A new game should be created primarily by combining existing engine capabilities and game data.
New engine functionality should only be required when a game needs a genuinely new capability.
2.4 Strict interface contracts
Every module must have documented interfaces, input/output definitions, dependencies, and test requirements.
AI-generated code must not independently invent incompatible interfaces.
2.5 Incremental development
The project must always remain in a compilable state.
Each development phase must:
•	Build on previously completed phases.
•	Include unit tests.
•	Include integration tests where appropriate.
•	Include a working demonstration when practical.
•	Update project documentation.
•	Update the development progress log.
No phase should silently replace or break an existing interface.
________________________________________
PART II — TECHNICAL ARCHITECTURE
3. Recommended technology stack
Use free and permissively licensed dependencies wherever practical.
Component	Recommended technology
Programming language	C++20
Compiler	MSVC / Visual Studio
Build system	CMake
Graphics and windowing	SDL3
Editor interfaces	Dear ImGui
Data serialization	JSON
JSON library	nlohmann/json
Unit testing	Catch2
Asset packaging	Custom archive format
Version control	Git
Documentation	Markdown
All third-party dependencies must have their licenses recorded in a THIRD_PARTY_LICENSES document.
Do not introduce a dependency without explaining its purpose, license, maintenance status, and alternatives.
The engine should use SDL3 for rendering support, input, audio, window management, and platform interaction.
Dear ImGui should initially be used for developer-facing editors, not necessarily for the final game's player-facing menus.
4. Proposed repository structure
Use a monorepo so that all components share the same version-controlled interfaces.
text
RetroForge/
│
├── CMakeLists.txt
├── CMakePresets.json
├── README.md
├── CHANGELOG.md
├── THIRD_PARTY_LICENSES.md
│
├── docs/
│   ├── ARCHITECTURE.md
│   ├── DATA_FORMATS.md
│   ├── API_CONTRACTS.md
│   ├── DEVELOPMENT_ROADMAP.md
│   ├── PROGRESS_LOG.md
│   └── TESTING_GUIDE.md
│
├── third_party/
│
├── shared/
│   ├── core/
│   ├── identifiers/
│   ├── serialization/
│   ├── validation/
│   └── data_models/
│
├── engine/
│   ├── core/
│   ├── graphics/
│   ├── audio/
│   ├── input/
│   ├── world/
│   ├── entities/
│   ├── animation/
│   ├── collision/
│   ├── movement/
│   ├── inventory/
│   ├── equipment/
│   ├── interaction/
│   ├── events/
│   ├── dialogue/
│   ├── combat/
│   ├── characters/
│   ├── multiplayer/
│   ├── camera/
│   ├── ui/
│   ├── save/
│   └── resources/
│
├── editors/
│   ├── asset_manager/
│   ├── sprite_editor/
│   ├── animation_editor/
│   ├── object_editor/
│   ├── item_editor/
│   ├── equipment_editor/
│   ├── character_editor/
│   ├── map_piece_editor/
│   ├── map_editor/
│   ├── event_editor/
│   ├── dialogue_editor/
│   ├── screen_editor/
│   ├── menu_editor/
│   └── game_project_manager/
│
├── tools/
│   ├── asset_importer/
│   ├── project_validator/
│   ├── game_builder/
│   └── package_builder/
│
├── runtime/
│   └── game_launcher/
│
├── templates/
│   ├── top_down_adventure/
│   └── rpg/
│
├── examples/
│   └── test_game/
│
└── tests/
    ├── unit/
    ├── integration/
    ├── system/
    └── test_assets/
This is the target organization, not a requirement to create every directory immediately.
5. Core architectural model
The system must separate four kinds of information:
Definitions: What an object, weapon, character, or item is.
Instances: A particular object or item existing in a game world or inventory.
Runtime state: The current condition of the game, including player position, health, chest contents, quest progress, and active events.
Project configuration: The rules that determine how an individual game operates.
For example:
A sword definition specifies its name, appearance, damage, weight, and equipment slot.
A sword instance represents one particular sword in a chest or player's inventory.
Its runtime state may include durability, upgrades, or ownership.
The game project defines which sword definitions are available.
These concepts must not be mixed together.
6. Shared data standards
Every game asset must have:
•	A unique, persistent ID.
•	A human-readable name.
•	A defined asset type.
•	A schema version.
•	References to dependent assets using IDs.
•	Validation rules.
•	Optional descriptive metadata.
Never use array position, display name, or file order as an asset's permanent identity.
Use GUIDs or another stable unique identifier system.
Use versioned JSON files for editable project data.
The compiled game may use a more efficient binary representation.
Asset references must be validated before compilation.
7. Rendering and animation standards
The system must support a configurable logical rendering resolution.
Suggested starting resolutions:
•	256 × 224.
•	320 × 180.
•	320 × 240.
These are logical resolutions, not restrictions on the player's monitor.
The renderer should scale the logical image using nearest-neighbor scaling and integer scaling where possible.
Requirements:
•	Pixel-perfect rendering.
•	Configurable palettes.
•	Transparency.
•	Sprite sheets.
•	Tile-based graphics.
•	Layered rendering.
•	Configurable animation speed.
•	Deterministic animation timing.
•	Optional animation loops.
•	Animation transitions.
•	Animation events.
•	Directional animations.
•	Sprite flipping where appropriate.
Use a fixed 60 Hz simulation tick as the initial default, with rendering decoupled from simulation.
Animation frame duration must be specified explicitly, preferably in simulation ticks or milliseconds.
The engine must not depend on a particular art palette or a particular game's sprite dimensions.
________________________________________
PART III — ENGINE FUNCTIONALITY
8. Core engine
The engine must provide:
•	Application initialization.
•	Window management.
•	Rendering.
•	Input management.
•	Audio management.
•	Resource management.
•	Game-state management.
•	Scene management.
•	Timing and update loops.
•	Logging and error reporting.
•	Configuration loading.
•	Save-game support.
The engine should support loading a project definition and creating a playable game without requiring editor applications to run.

8.1 Audio subsystem
The audio subsystem must be a first-class engine module. It must remain independent of editor applications and expose engine-owned interfaces rather than SDL types. SDL3 is the initial platform audio backend, behind an abstraction that permits additional backends later.

The audio system must separate:
•	Audio device/backend management.
•	Real-time playback and voice management.
•	Audio mixing and routing.
•	Procedural synthesis and instruments.
•	Music sequencing and transport.
•	Audio asset loading and lifetime management.
•	Gameplay-facing playback control and event integration.

Real-time audio safety:
•	Audio processing must run independently of the rendering and simulation frame rates.
•	The real-time callback must not perform file I/O, blocking waits, general-purpose logging, or unbounded work.
•	Avoid dynamic allocation and blocking locks in the real-time processing path.
•	Submit playback and control requests from game/editor threads through a bounded, thread-safe command mechanism.
•	Define clear ownership and shutdown rules so audio resources are not destroyed while in use.

Mixer and playback requirements:
•	Support multiple simultaneous sound-effect voices and sequenced music playback.
•	Provide independent buses for music, sound effects, ambience, and user interface audio.
•	Support per-voice and per-bus volume, stereo panning, mute, and master volume.
•	Support voice limits, priority, and a predictable policy for handling voice exhaustion.
•	Support play, stop, pause, resume, restart, looping, and playback-position queries where applicable.
•	Support fades and crossfades without requiring gameplay code to implement sample-level mixing.

Music composition and sequencing:
•	Provide keyboard-based note entry using the computer keyboard; an external MIDI keyboard is optional future support and is not required for the initial workflow.
•	Support live note preview, recording, overdubbing where practical, octave changes, adjustable input latency, and configurable recording quantization.
•	Represent music as tracks, patterns, notes, instruments, and reusable song arrangements.
•	Support multiple tracks and simultaneous instruments, tempo in beats per minute, time signatures, note duration, velocity, rests, pattern reuse, and song loop regions.
•	Provide data structures that support piano-roll and step-sequencer editing in the editor.
•	Allow tempo changes during playback while preserving the pitch of sequenced notes.
•	Keep tempo changes distinct from playback-rate or pitch changes.

Instrument and sound generation:
•	Provide basic oscillator waveforms including square/pulse, triangle, sawtooth, and sine, plus noise generation.
•	Support sample-based instruments as well as procedural instruments.
•	Support configurable attack, decay, sustain, and release envelopes, base pitch, tuning, volume, pulse duty cycle, and basic modulation such as vibrato.
•	Provide reusable instrument presets.
•	Support procedural creation of short game sound effects such as jumps, hits, pickups, menu actions, and explosions.
•	Provide basic processing such as filters, delay/echo, reverb, distortion, pitch modulation, and bit-depth/sample-rate reduction. Advanced mastering is outside the initial scope.

Sample import and conversion:
•	Import common source formats through explicitly selected and licensed decoder dependencies; WAV is the baseline format, with OGG and MP3 supported when the selected decoder configuration permits.
•	Convert source audio into self-contained RetroForge sample assets rather than requiring original source files at runtime.
•	Support trimming, silence removal, sample slicing, loop-point editing, resampling, bit-depth reduction, mono/stereo conversion, normalization, reverse playback, and pitch/root-note assignment.
•	Allow converted samples to be used as one-shot effects, looped effects, or instrument sample zones.
•	Preserve source files only as editor-side inputs where the user chooses to keep them.
•	Do not require automatic full-song-to-MIDI transcription. Converting an audio recording into a simplified sample is a separate and more reliable workflow; automatic note or instrument extraction is a future enhancement.

Dynamic music and gameplay control:
•	Expose stable commands for playing, stopping, pausing, resuming, fading, and crossfading music.
•	Support switching tracks immediately or at the next bar or loop boundary.
•	Support changing sequenced music tempo, playback rate, pitch, volume, and active loop region during gameplay.
•	Support audio effects and parameter changes while a sound or track is playing where the effect permits.
•	Allow audio commands to be called by game systems, animation events, data-driven event actions, and future visual or code-based scripting.
•	Provide event actions for playing sound effects, starting or changing music, stopping music, setting tempo, setting bus/voice volume, fading, and applying supported effects.
•	Make repeated trigger behavior explicit so an event does not unintentionally restart the same music on every update.
•	Handle missing or invalid audio references through structured errors and validation rather than crashing.

Asset and runtime separation:
•	Audio sample data must be stored in an appropriate binary asset payload; JSON should store metadata, settings, and references rather than large arrays of sample values.
•	Audio asset definitions must use stable asset IDs, schema versions, and explicit dependency references.
•	Keep editable source/composition data separate from runtime playback state and any compiled representation.
•	Initial asset categories should include audio samples, instruments, sound effects, music tracks, reusable audio presets, and transition definitions where useful.
•	Validate sample properties, instrument references, track patterns, loop ranges, and dependency integrity before building a game.
•	The runtime must be able to load packaged audio assets without loading or linking editor applications.

9. Sprite and animation system
Sprites must support:
•	Individual images.
•	Sprite sheets.
•	Multiple directional frames.
•	Transparency.
•	Palette information.
•	Optional animation offsets.
•	Animation frame durations.
•	Animation loops.
•	Animation completion callbacks.
•	Animation transition definitions.
Animations must be reusable by multiple objects and characters.
An animation may contain named events, such as:
•	Play sound.
•	Enable attack hitbox.
•	Disable attack hitbox.
•	Spawn visual effect.
•	Change movement state.
•	Trigger an event.
10. Object and entity system
An entity is an instance of something that exists in the game.
Examples:
•	Player.
•	Enemy.
•	NPC.
•	Chest.
•	Door.
•	Switch.
•	Breakable object.
•	Collectible.
•	Projectile.
•	Environmental object.
Entities should be composed of reusable components rather than implemented as large specialized classes.
Initial component types:
•	Transform.
•	Sprite renderer.
•	Animation controller.
•	Collider.
•	Movement controller.
•	Health.
•	Statistics.
•	Inventory.
•	Equipment.
•	Interaction.
•	Event receiver.
•	AI controller.
•	Ownership.
•	Persistence.
The system should support custom component types through controlled engine extensions.
11. Item system
Items must be independent definitions that can be instantiated and placed into inventories.
Each item may have:
•	Unique ID.
•	Name.
•	Description.
•	Sprite.
•	Icon.
•	Category.
•	Value.
•	Weight.
•	Stack limit.
•	Maximum quantity.
•	Usability.
•	Consumable status.
•	Quest-item status.
•	Equipment status.
•	Custom properties.
The system must support currency as an item or a dedicated configurable currency resource.
Currency must support multiple denominations if configured by the game.
Items should be able to trigger game events when collected, used, dropped, sold, or otherwise interacted with.
12. Inventory system
The inventory system must be reusable by:
•	Players.
•	NPCs.
•	Chests.
•	Containers.
•	Shops.
•	Other entities.
Each inventory must support configurable restrictions.
Possible restrictions:
•	Unlimited capacity.
•	Maximum number of item stacks.
•	Maximum total item quantity.
•	Maximum total weight.
•	Per-item restrictions.
•	Category restrictions.
•	Custom game-defined restrictions.
The engine must support changing inventory restrictions during gameplay through events.
For example:
•	A backpack increases the maximum weight.
•	A character loses carrying capacity.
•	A game event temporarily removes the ability to carry weapons.
•	A quest unlocks additional inventory slots.
Inventory operations must be atomic and validated.
Moving an item from one inventory to another must either complete successfully or leave both inventories unchanged.
13. Equipment system
Support:
•	Weapons.
•	Armor.
•	Shields.
•	Accessories.
•	Clothing.
•	Custom equipment categories.
Equipment definitions must specify:
•	Equipment slot.
•	Character requirements.
•	Attribute modifications.
•	Protection values.
•	Attack values.
•	Weight.
•	Durability.
•	Special effects.
•	Visual appearance.
•	Equip and unequip events.
The engine must support:
•	Equipping.
•	Unequipping.
•	Swapping equipment.
•	Equipment restrictions.
•	Equipment-derived statistics.
•	Visual changes.
•	Event-triggered equipment effects.
Equipment slots must be configurable by the game.
14. Containers and chests
Containers must use the same inventory subsystem as characters.
Three initial interaction modes are required:
Automatic collection: Opening the container automatically transfers eligible contents into the character's inventory.
Loot interface: Opening the container displays its contents and allows the player to select which items to take.
Shared storage: The player can transfer items in both directions between their inventory and the container.
Additional settings:
•	Locked/unlocked.
•	Key requirements.
•	One-time opening.
•	Persistent contents.
•	Respawning contents.
•	Opening animation.
•	Opening sound.
•	Interaction events.
•	Container-specific inventory limits.
The system must handle failed transfers without losing items.
15. Movement and collision
Movement must be configurable by game and character.
Support:
•	Four-direction movement.
•	Eight-direction movement.
•	Variable movement speed.
•	Acceleration and deceleration.
•	Walking.
•	Running.
•	Jumping.
•	Falling.
•	Swimming.
•	Climbing.
•	Slowed movement.
•	Movement modifiers.
•	Collision with objects.
•	Terrain-based movement restrictions.
Movement capabilities must be defined independently from the character's visual appearance.
For example, a character may gain swimming or jumping abilities through equipment, an event, or a status effect.
The initial engine should use a consistent collision and movement interface so that alternative movement models can be introduced later.
16. Maps and world construction
The system must support three levels of world construction:
Tiles: Individual graphical and collision elements.
Map pieces: Reusable sections of a map, such as rooms, corridors, buildings, or terrain sections.
Complete maps: Collections of connected map pieces.
Map pieces must support:
•	Multiple visual layers.
•	Collision layers.
•	Object placement.
•	Entry and exit points.
•	Named connection points.
•	Environmental settings.
•	Music settings.
•	Event triggers.
•	Lighting or palette settings where supported.
Complete maps must support:
•	Connecting map pieces.
•	Connection validation.
•	Different map sizes.
•	Named locations.
•	World transitions.
•	Persistent objects.
•	Map-specific settings.
Map pieces must be reusable in multiple locations without unintentionally sharing runtime state.
17. Reputation, quest, event and trigger systems
Reputation and quests are reusable gameplay systems, not special cases embedded
inside the event interpreter or dialogue system.

The reputation system must support:
•	Reputation targets such as factions, organizations and individuals.
•	Independent reputation values for each actor/target relationship.
•	Game-defined minimums, maximums, defaults and named reputation levels.
•	Requirements based on reputation values, levels and threshold crossings.
•	Notifications for value changes, level changes and threshold crossings.

The quest system must support:
•	Reusable quest definitions and separate mutable runtime quest instances.
•	Multiple simultaneous quests with prerequisites and availability requirements.
•	Quest states, ordered steps, objectives, progress and optional branching.
•	Objectives advanced by items, interactions, dialogue, locations and world events.
•	Rewards including items, currency, statistics and reputation.
•	Runtime-created quests, steps and objectives.
•	Quest and step lifecycle notifications.

The event system must be data-driven and must not require users to write C++ scripts.
An event consists of one or more ordered actions. A trigger determines when an
event runs. Gameplay systems publish typed notifications; event conditions and
triggers can react to those notifications without the gameplay systems depending
on the event interpreter.

Supported trigger types should include:
•	Player enters or exits an area.
•	Object interaction or container opened.
•	Item collected or used.
•	Entity defeated or location reached.
•	Timer expires.
•	Dialogue completes.
•	Another event completes.
•	Game starts or map loads.
•	Game state or event variable changes.
•	Reputation value changes, level changes or threshold crossings.
•	Quest becomes available or active.
•	Quest step/objective completes.
•	Quest completes, fails or is abandoned.

Initial action types:
•	Display message or start dialogue.
•	Change variables and game state.
•	Give/remove items and change inventory limits.
•	Spawn/remove entities.
•	Open/close doors and change maps.
•	Change character statistics or movement capabilities.
•	Change reputation.
•	Activate, progress, complete, fail or abandon quests.
•	Create runtime quests and add runtime steps/objectives.
•	Create, enable, disable or remove runtime events and triggers.
•	Play sound effects, control music/audio and play animations.
•	Start another event.

The event interpreter must support sequential actions, conditions, branching,
delays, variables, reusable definitions, cancellation, completion notifications,
execution limits and structured error reporting. Runtime-created quest steps
must be able to register triggers and dispatch events. Runtime-created content
must have explicit ownership and persistence rules.

Prevent accidental infinite event loops and duplicate side effects. Queue
notification-driven work with deterministic ordering and bounded execution.
Events must never execute arbitrary C++ code from project data.


Character progression, abilities and crafting are planned extensions of these
systems. They must remain data-driven and reusable across game genres.

Character experience and levels must support:
•	Independent progression for each character, not just the currently controlled player.
•	Configurable experience awards from quests, combat, exploration, interactions and other game events.
•	Game-defined level thresholds, maximum-level rules and level-up rewards.
•	Rewards that can modify statistics, grant abilities, unlock skill nodes or grant items/currency.
•	Level and experience notifications usable by UI, quests, events and triggers.
•	Save/load of each character's current experience and level, with deterministic threshold handling.

Skill trees and abilities must support:
•	Multiple game-defined trees, branches, prerequisites, ranks and unlock costs.
•	Character-specific learned/unlocked nodes, separate from reusable tree definitions.
•	Unlocks that grant passive modifiers, active abilities or spells.
•	Prerequisites based on levels, statistics, other nodes, quests, items or game-defined conditions.
•	Validation against cycles, missing references, impossible prerequisites and invalid costs.

Spells and reusable effects must support both permanent and temporary acquisition.
A spell may be granted permanently by a quest, reward or skill-tree node, or be
made available temporarily by an item, event or timed effect. A spell may be
used as an attack, weapon-like action, targeted ability or interaction with a
world object. Spell definitions describe targeting, use requirements, costs,
results and notifications; using a spell must not require a unique hardcoded
engine path for each spell.

Temporary effects may be beneficial or harmful and may apply immediately, over
time, or at defined intervals. Effects must support duration, stacking and
refresh rules, removal/expiration behaviour, and periodic or scheduled actions
where configured. Effects may publish typed notifications and request events or
triggers, including when applied, changed, periodically processed or expired.
Permanent learned abilities and temporary active effects are distinct runtime
concepts: removing an effect must not accidentally remove a permanently learned
ability.

Object use and spells should share reusable result/effect contracts where
practical. An object can apply effects, cause damage, alter world state, create
an entity, consume resources or dispatch a defined event. Results must be
validated and reported consistently to callers and notification subscribers.

Crafting must support data-driven recipes that combine two or more input objects
into one or more outputs. A recipe may optionally require a tool, consume that
tool or merely require it to be present, and charge configurable costs such as
currency or other resources. Recipe validation and execution must be atomic:
all inputs and costs are checked before consumption, and a failed craft leaves
the inventory and wallet unchanged. Recipes must define quantities, output
quantities, tool rules, costs and any required conditions without embedding
executable C++ in project data.

________________________________________
PART IV — CHARACTERS AND MULTIPLAYER
18. Character system
Characters must be defined independently of player-control assignments.
A character definition includes:
•	Appearance.
•	Animations.
•	Movement capabilities.
•	Statistics.
•	Health.
•	Inventory.
•	Equipment.
•	Interaction capabilities.
•	AI behavior.
•	Event references.
A character may be:
•	Controlled by a human player.
•	Controlled by the game.
•	Temporarily controlled by an event.
•	Inactive.
•	Following another character.
•	Staying at a location.
The engine must not assume that the first character is always controlled by player one or that every character is permanently assigned to a human.

Each character may also own independent progression state, including experience,
level, learned skill-tree nodes, permanently learned abilities/spells and active
temporary effects. These values belong to the character, not to the player
input device or control assignment. Character definitions and skill/spell
catalogues are reusable project data; progression, unlocks and active effects
are mutable playthrough state.

19. Multiplayer and companion control
The project configuration must have two possible player requirements:
Single-player required: The game can be completed with one human player. It may still support a second human player.
Two-player required: Two live characters must be active during normal gameplay, but a single human may control both characters.
The game must support these control configurations:
Mode A: One human, one character
The human controls the primary character.
A secondary character may be absent.
Mode B: One human, two characters
The human controls one character at a time.
The other character can:
•	Follow the controlled character.
•	Stay in a location.
•	Follow until told to stay.
•	Resume following.
•	Be switched into direct control.
A character-switch action changes which character receives direct input.
The previously controlled character resumes its configured follow/stay behavior.
Mode C: Two humans, two characters
Each human controls one character.
The game supports split-screen rendering.
Each player has an independent camera.
The split-screen layout must be configurable, initially supporting horizontal and vertical divisions.
Mode D: Player joins or leaves during gameplay
The engine must support player connection and disconnection at runtime.
When a second human joins:
•	Assign the available character.
•	Enable the second input context.
•	Enable split-screen if configured.
•	Preserve both characters' existing game state.
When a second human leaves:
For a single-player-required game:
•	Remove the second live character if the game configuration specifies that behavior.
•	Alternatively, transfer the character to inactive storage if configured.
For a two-player-required game:
•	Return the second character to AI follow or stay behavior.
•	Allow the remaining human to switch between characters.
•	Preserve the second character's inventory, equipment, statistics, and world state.
Player joining and leaving must not duplicate or destroy character inventories.
19.1 Input architecture
Input devices must be separate from characters.
The system should have:
•	Input device manager.
•	Player input contexts.
•	Character control assignments.
•	Configurable bindings.
•	Input reassignment.
•	Keyboard support.
•	Controller support.
•	Multiple controllers.
The distinction between a human player, an input device, and a character must remain explicit throughout the engine.
________________________________________
PART V — USER INTERFACE AND GAME PRESENTATION
20. Standard menu system
The engine must provide reusable player-facing UI components.
Initial components:
•	Title screen.
•	Main menu.
•	New game.
•	Continue game.
•	Load game.
•	Save game.
•	Pause menu.
•	Settings.
•	Inventory.
•	Equipment.
•	Character statistics.
•	Dialogue.
•	Shop.
•	Chest interface.
•	Game over.
•	Credits.
The UI must be configurable by individual games.
Support:
•	Menu backgrounds.
•	Sprites and icons.
•	Text.
•	Cursor animation.
•	Selection highlighting.
•	Sound effects.
•	Keyboard navigation.
•	Controller navigation.
•	Configurable screen layouts.
21. Inventory and equipment UI
The inventory interface must support:
•	Item lists.
•	Item grids.
•	Item descriptions.
•	Item quantities.
•	Weight indicators.
•	Capacity indicators.
•	Equipment slots.
•	Item selection.
•	Item usage.
•	Item dropping.
•	Item transfer.
•	Equipment swapping.
The UI must read from the engine's inventory and equipment systems rather than maintaining separate inventory data.
22. Title screens and cutscenes
Support:
•	Static title screens.
•	Animated title screens.
•	Intro sequences.
•	Cutscenes.
•	Dialogue sequences.
•	Scene transitions.
•	Credits.
•	Ending screens.
A screen sequence should consist of configurable visual elements, animations, text, audio, timing, and event references.
Cutscenes should be able to temporarily control character movement, input, camera behavior, and game state.
________________________________________
PART VI — EDITOR APPLICATIONS
23. Editor design
Editors should be independent applications or independent modules within a common editor application.
The first implementation should favor a shared editor framework to reduce duplicated code.
Every editor must:
•	Load and save standardized project files.
•	Validate its data.
•	Display asset previews.
•	Support asset selection.
•	Preserve stable asset IDs.
•	Provide meaningful error messages.
•	Support undo/redo where appropriate.
•	Avoid silently overwriting unrelated project data.
24. Planned editors
Editor	Primary purpose
Asset Manager	Import, organize, and preview assets
Sprite Editor	Create and edit sprites
Animation Editor	Build animations and timing
Audio and Music Editor	Compose keyboard-recorded music, edit tracks and patterns, create instruments and procedural sound effects, and preview audio
Sample Editor	Import, trim, slice, simplify, loop, and convert source audio into reusable game samples
Object Editor	Configure game entities
Item Editor	Create items and consumables
Equipment Editor	Create weapons and armor
Character Editor	Configure characters and attributes
Map Piece Editor	Create reusable map sections
Map Editor	Connect map pieces into complete maps
Event Editor	Create triggers, conditions, and actions
Dialogue Editor	Create dialogue trees
Screen Editor	Create title screens and cutscenes
Menu Editor	Configure player-facing menus
Project Manager	Configure games and manage assets
An editor should never be allowed to save invalid data without clearly warning the user.

Audio and music authoring requirements:
•	The Audio and Music Editor must provide computer-keyboard note entry, live preview, recording, quantization, octave selection, and sequence editing. Keyboard entry is the required initial workflow; external MIDI keyboard support is optional future work.
•	Provide track, pattern, instrument, tempo, time-signature, and loop editing, with both piano-roll and step-sequencer views.
•	Provide instrument preset editing and procedural sound-effect creation using the runtime synthesizer's supported parameters.
•	The Sample Editor must import supported source formats and provide waveform preview, trimming, slicing, loop points, resampling, bit-depth reduction, mono/stereo conversion, normalization, reverse playback, and root-pitch assignment.
•	Preview and export the exact processed sample asset that the runtime will load.
•	Keep original source files separate from processed game assets and clearly report unsupported formats or conversion failures.
•	Use the shared asset registry, IDs, serialization, dependency resolution, and validation framework. Do not create an editor-only audio asset identity system.
•	Provide undo/redo for destructive sample edits and composition changes where practical; preserve editable project data when producing runtime-ready audio assets.
________________________________________
PART VII — GAME PROJECT AND COMPILATION
25. Game project configuration
Each game must have a master project definition.
It should include:
•	Game ID.
•	Game name.
•	Version.
•	Description.
•	Logical screen resolution.
•	Graphics configuration.
•	Audio configuration.
•	Default input configuration.
•	Player requirements.
•	Multiplayer configuration.
•	Starting map.
•	Starting characters.
•	Starting inventories.
•	Available asset libraries.
•	Menu configuration.
•	Title screen.
•	Save-game configuration.
•	Gameplay settings.
•	Game-specific rules.
The game definition must reference other assets using IDs.
26. Game build process
The game builder must perform these operations:
1.	Load the master game definition.
2.	Identify all referenced assets.
3.	Resolve dependencies.
4.	Validate all references.
5.	Validate data schemas.
6.	Validate maps and connections.
7.	Validate events and triggers.
8.	Validate starting characters and items.
9.	Check required engine features.
10.	Compile or convert asset data into runtime formats.
11.	Package assets.
12.	Include the required engine runtime.
13.	Produce the final executable.
14.	Produce a build report.
The build must fail with useful diagnostics if required assets or references are invalid.
26.1 Standalone executable
The initial distribution target is one Windows executable containing the game runtime and packaged game resources.
Use an embedded resource archive or equivalent packaging method.
The executable must not require the editor applications or the original project directory.
Any unavoidable runtime dependencies must be documented and included where licensing permits.
Support both Debug and Release builds.
________________________________________
PART VIII — DEVELOPMENT PHILOSOPHY
27. AI-assisted development requirements
The system will be developed primarily through AI-generated code.
Therefore:
•	Build one module at a time.
•	Give the AI the architecture specification.
•	Give the AI the relevant existing interface files.
•	Give the AI the current progress log.
•	Give the AI a narrowly defined deliverable.
•	Require compilation.
•	Require tests.
•	Require documentation.
•	Require an explicit list of modified files.
•	Require an explicit list of remaining limitations.
Do not ask an AI to implement an entire engine in one prompt.
Do not allow it to rewrite existing working modules merely because it prefers a different architecture.
Do not accept code that has not been compiled and tested.
27.1 Source-control policy
Use Git from the beginning.
Every completed milestone should have:
•	A clean build.
•	Passing tests.
•	Updated documentation.
•	A progress log entry.
•	A version-control commit.
AI agents should not overwrite unrelated files.
Before modifying an existing module, the AI must inspect its public interfaces and existing tests.
27.2 Definition of completion
A module is complete only when:
1.	Its public interface is documented.
2.	Its implementation is present.
3.	Its unit tests pass.
4.	Its integration requirements are satisfied.
5.	It compiles with the complete project.
6.	It has no known blocking defects.
7.	Its dependencies are documented.
8.	Its progress log entry is complete.
PART IX — IMPLEMENTATION ROADMAP
28. Phase overview
Phase	Deliverable	Completion milestone
0	Project foundation	Empty project builds
1	Shared core and utilities	Core library tested
2	Data models and serialization	Assets load and save
3	Validation framework	Invalid projects detected
4	Rendering and window system	Pixel-art test application
5	Resource and sprite systems	Sprites render correctly
6	Animation system	Timed animations work
7	Entity and component system	Entities created and managed
8	Collision and movement	Playable movement demonstration
9	Tile and map systems	Maps load and render
10	Map pieces and world transitions	Connected maps work
11	Items and inventory	Inventory operations work
12	Equipment and character systems	Equipping and statistics work
13	Containers and interactions	Chest functionality works
14	Reputation, quests, events and triggers	Reactive RPG gameplay works
15	Input and multiplayer	Character switching and split-screen
16	UI and menu systems	Playable menu and inventory UI
17	Dialogue and cutscenes	Sequences play correctly
18	Audio runtime, sequencing, gameplay integration, and save systems	Audio plays and responds to game events; complete game state persists
19	Editor framework	Common editor infrastructure
20	Individual editors	Content creation tools
21	Game project manager	Complete game definitions
22	Builder and packaging	Standalone executable
23	Integration and demonstration games	End-to-end validation
24	Release hardening	Release-ready system
The phases are sequential at the architectural level. Some work can be parallelized once interfaces are stable.
________________________________________
PART X — STANDARD INSTRUCTIONS FOR ALL AI CODING PROMPTS
29. Mandatory instructions
Append the following instructions to every implementation prompt.
Universal AI development instructions
You are contributing to RetroForge, a modular C++20 game development system.
Before making changes:
1.	Inspect the existing repository.
2.	Read README.md.
3.	Read docs/ARCHITECTURE.md.
4.	Read docs/API_CONTRACTS.md.
5.	Read docs/DATA_FORMATS.md.
6.	Read docs/PROGRESS_LOG.md.
7.	Inspect all relevant existing source files.
8.	Inspect existing tests.
9.	Identify dependencies and interface constraints.
Do not assume that the repository matches an earlier description if the actual files show otherwise.
Implementation rules:
•	Use C++20.
•	Follow the existing naming and formatting conventions.
•	Use RAII and appropriate ownership semantics.
•	Prefer standard-library functionality when practical.
•	Avoid unnecessary dependencies.
•	Do not introduce global mutable state.
•	Avoid circular dependencies.
•	Keep engine code independent of editor code.
•	Keep game-specific behavior data-driven.
•	Use stable asset identifiers.
•	Handle invalid input safely.
•	Provide useful error messages.
•	Do not silently ignore errors.
•	Do not introduce placeholder implementations that appear complete.
•	Do not break existing public interfaces without an approved migration.
•	Update CMake configuration as needed.
•	Add appropriate automated tests.
Testing requirements:
1.	Build the affected module.
2.	Build the complete project.
3.	Run relevant unit tests.
4.	Run relevant integration tests.
5.	Verify existing tests still pass.
6.	Report any tests that could not be executed.
When finished, provide:
•	Summary of implementation.
•	Complete list of files created.
•	Complete list of files modified.
•	Public classes and functions added.
•	Public interfaces changed.
•	Dependencies introduced.
•	Build instructions.
•	Test results.
•	Known limitations.
•	Remaining work.
•	Suggested next milestone.
Update docs/PROGRESS_LOG.md with a dated entry.
Do not claim that something compiles or passes tests unless you actually executed the relevant commands and observed the result.
If a required architectural decision is missing, identify the issue and propose a solution before making an incompatible design decision.
________________________________________
PART XI — INDIVIDUAL DEVELOPMENT PROMPTS
Phase 0 — Project foundation
Step 0.1 — Create repository and build system
Objective: Establish the complete C++ project structure and build infrastructure.
AI prompt:
Create the initial RetroForge C++20 project.
Implement:
1.	Root CMakeLists.txt.
2.	CMakePresets.json.
3.	Initial directory structure.
4.	A shared core library target.
5.	An engine library target.
6.	An editor framework target.
7.	A runtime executable target.
8.	A test executable target.
9.	Basic dependency management.
10.	A minimal application entry point.
Use SDL3 as a future engine dependency, but do not implement rendering yet.
Use CMake FetchContent or an appropriately documented vendored dependency strategy.
Configure the project for Windows 64-bit with MSVC.
Enable CTest.
Create a minimal executable that starts, prints a version message, and exits successfully.
Do not create empty source files for every future feature. Only establish the initial infrastructure and necessary directories.
Checkpoint:
•	Configure with CMake.
•	Build Debug.
•	Build Release.
•	Run the application.
•	Run CTest.
•	Verify all targets are recognized.
•	Verify the project works from a clean checkout.
Next deliverable: A stable buildable project foundation.
________________________________________
Phase 1 — Shared core and utilities
Step 1.1 — Core types and identifiers
AI prompt:
Implement the RetroForge shared core library.
Create reusable foundational types including:
•	Result and error types.
•	Error categories.
•	Logging interfaces.
•	Stable unique asset identifiers.
•	Entity identifiers.
•	Version identifiers.
•	Basic mathematical types.
•	2D integer and floating-point vectors.
•	Rectangle and bounding-box structures.
•	Color representation.
•	Common enumerations.
Use strongly typed identifiers to prevent accidental mixing of asset IDs, entity IDs, and other identifiers.
Provide comparison, hashing, and serialization support where appropriate.
Avoid unnecessary functionality.
Checkpoint:
•	Identifier generation and comparison tests.
•	Hashing tests.
•	Vector arithmetic tests.
•	Rectangle intersection tests.
•	Error handling tests.
Step 1.2 — File and resource utilities
AI prompt:
Implement shared filesystem and resource utilities.
Include:
•	Safe file reading.
•	Safe file writing.
•	Directory creation.
•	Directory enumeration.
•	File extension detection.
•	Relative path resolution.
•	Project-root resolution.
•	Atomic file replacement where supported.
•	Resource path validation.
Prevent project asset references from unintentionally resolving outside the project directory.
Create unit tests using temporary directories.
Checkpoint:
•	Read and write tests.
•	Missing file handling.
•	Invalid path handling.
•	Relative path tests.
•	Windows path compatibility.
________________________________________
Phase 2 — Data models and serialization
Step 2.1 — Shared asset model
AI prompt:
Create the foundational asset data model for RetroForge.
Implement:
•	Asset base metadata.
•	Stable asset IDs.
•	Asset type enumeration.
•	Schema version.
•	Display name.
•	Description.
•	Dependency references.
•	Common serialization interfaces.
Define a consistent approach for all future asset definitions.
Separate asset definitions from runtime instances.
Create an asset registry interface that supports registration, lookup by ID, enumeration, and duplicate detection.
Do not implement specific game assets yet.
Checkpoint:
•	Register assets.
•	Find assets by ID.
•	Detect duplicates.
•	Reject invalid identifiers.
•	Verify definitions are independent of runtime instances.
Step 2.2 — JSON serialization framework
AI prompt:
Implement the project's JSON serialization framework using nlohmann/json.
Create reusable serialization and deserialization support.
Requirements:
•	Schema version checking.
•	Required-field validation.
•	Optional-field defaults.
•	Unknown-field policy.
•	Useful error reporting.
•	File loading and saving.
•	Serialization round-trip consistency.
•	Support for stable IDs and references.
Ensure that future asset types can implement serialization without duplicating file-handling logic.
Create sample serialized assets and tests.
Checkpoint:
•	Save and reload sample data.
•	Detect missing required fields.
•	Detect unsupported schema versions.
•	Test malformed JSON.
•	Verify round-trip equality.
Step 2.3 — Asset reference resolution
AI prompt:
Implement the shared asset dependency resolver.
It must:
•	Identify referenced asset IDs.
•	Resolve references against the asset registry.
•	Detect missing references.
•	Detect duplicate IDs.
•	Detect circular dependencies where inappropriate.
•	Produce a dependency graph.
•	Provide useful diagnostic information.
The system must support assets that depend on other assets, such as animations referencing sprites and characters referencing animations.
Create tests with valid, missing, duplicated, and circular references.
Checkpoint:
•	Valid dependencies resolve.
•	Invalid dependencies produce diagnostics.
•	Dependency order is deterministic.
________________________________________
Phase 3 — Validation framework
Step 3.1 — Common validation system
AI prompt:
Implement a reusable validation framework.
Create:
•	ValidationResult.
•	ValidationMessage.
•	Severity levels.
•	Error codes.
•	Object-level validators.
•	Project-level validators.
•	Validation aggregation.
Every future asset type must be able to provide validation rules.
The validator should distinguish errors that prevent compilation from warnings that allow compilation.
Provide formatted diagnostic output.
Checkpoint:
•	Valid assets pass.
•	Invalid assets fail.
•	Warnings remain distinguishable from errors.
•	Multiple errors can be reported together.
________________________________________
Phase 4 — Graphics and window management
Step 4.1 — SDL3 application framework
AI prompt:
Implement the SDL3-based application and window framework.
Create:
•	SDL initialization and shutdown.
•	Window creation.
•	Window resizing.
•	Fullscreen handling.
•	Event polling.
•	Application lifecycle.
•	Error handling.
•	Clean shutdown.
•	Basic application configuration.
Separate platform initialization from engine gameplay functionality.
Create a minimal windowed demonstration.
Checkpoint:
•	Window opens.
•	Window closes cleanly.
•	Resize works.
•	Fullscreen works.
•	No resource leaks during repeated startup/shutdown.
Step 4.2 — Pixel-art renderer
AI prompt:
Implement the initial 2D pixel-art rendering subsystem.
Requirements:
•	Configurable logical resolution.
•	Render target.
•	Nearest-neighbor scaling.
•	Integer scaling where possible.
•	Letterboxing.
•	Sprite rendering interface.
•	Layer ordering.
•	Transparency.
•	Camera-independent rendering.
•	Window resizing without distortion of logical pixel dimensions.
Use SDL3 rendering capabilities.
Keep rendering independent from game entity management.
Create a demonstration that renders colored rectangles and a test sprite at multiple window sizes.
Checkpoint:
•	Pixel edges remain sharp.
•	Logical resolution remains constant.
•	Letterboxing works.
•	No unwanted smoothing.
•	Different display sizes render correctly.
________________________________________
Phase 5 — Resources and sprites
Step 5.1 — Resource manager
AI prompt:
Implement the engine resource manager.
Support:
•	Loading image resources.
•	Resource IDs.
•	Resource caching.
•	Reference management.
•	Resource unloading.
•	Missing-resource diagnostics.
•	Duplicate-load prevention.
•	Safe shutdown.
Keep resource loading separate from sprite rendering.
Provide an interface that future audio, font, and animation resources can reuse.
Checkpoint:
•	Repeated resource requests do not unnecessarily reload assets.
•	Missing resources produce errors.
•	Resources are released correctly.
Step 5.2 — Sprite definitions and rendering
AI prompt:
Implement sprite asset definitions and runtime sprite rendering.
Support:
•	Individual images.
•	Sprite-sheet regions.
•	Source rectangles.
•	Transparency.
•	Display size.
•	Origin points.
•	Horizontal and vertical flipping.
•	Rendering offsets.
•	Asset ID references.
Separate sprite definition data from the loaded GPU resource.
Create a test scene showing several sprites and sprite-sheet regions.
Checkpoint:
•	Correct sprite selection.
•	Correct transparency.
•	Correct positioning.
•	Correct flipping.
•	Correct scaling.
________________________________________
Phase 6 — Animation system
Step 6.1 — Animation definitions
AI prompt:
Implement animation asset definitions.
An animation must support:
•	Unique ID.
•	Name.
•	Referenced sprite frames.
•	Frame durations.
•	Looping.
•	One-shot playback.
•	Playback direction.
•	Optional animation events.
•	Completion behavior.
Use explicit frame timing.
The animation format must not assume all animations have the same frame count or speed.
Checkpoint:
•	Valid animations load.
•	Missing frames are detected.
•	Invalid durations are rejected.
•	Animation definitions serialize correctly.
Step 6.2 — Animation runtime controller
AI prompt:
Implement the runtime animation controller.
Support:
•	Start animation.
•	Stop animation.
•	Pause.
•	Resume.
•	Restart.
•	Change animation.
•	Update elapsed time.
•	Advance frames.
•	Looping.
•	One-shot completion.
•	Animation event dispatch.
•	Deterministic timing.
Animation updates must use the engine simulation clock rather than rendering frame rate.
Prevent skipped or repeated animation events when frame updates vary.
Create tests using a controllable simulated clock.
Checkpoint:
•	Exact frame timing.
•	Correct loop behavior.
•	Correct completion callbacks.
•	Correct pause/resume behavior.
•	Consistent results at different rendering frame rates.
________________________________________
Phase 7 — Entities and components
Step 7.1 — Entity management
AI prompt:
Implement the engine entity management system.
Support:
•	Creating entities.
•	Destroying entities.
•	Stable runtime entity IDs.
•	Entity lookup.
•	Active/inactive state.
•	Entity metadata.
•	Entity lifecycle.
•	Safe entity destruction during updates.
Use a lightweight component-based architecture.
Avoid implementing a complicated ECS framework unless justified by measurable requirements.
Checkpoint:
•	Entity creation and removal.
•	ID uniqueness.
•	Safe destruction.
•	Deterministic update behavior.
Step 7.2 — Component framework
AI prompt:
Implement the reusable entity component framework.
Support component registration, attachment, removal, lookup, and lifecycle management.
Create initial components:
•	Transform.
•	Sprite renderer.
•	Animation controller.
•	Collider.
•	Movement controller.
•	Health.
•	Statistics.
•	Inventory reference.
•	Equipment reference.
•	Interaction.
•	Event receiver.
Components should depend on interfaces rather than directly accessing unrelated engine internals.
Checkpoint:
•	Add and remove components.
•	Retrieve components.
•	Prevent invalid duplicate components.
•	Test component lifecycle.
•	Verify entity destruction releases components.
________________________________________
Phase 8 — Collision and movement
Step 8.1 — Collision system
AI prompt:
Implement the initial 2D collision subsystem.
Support:
•	Axis-aligned bounding boxes.
•	Overlap detection.
•	Solid collision.
•	Trigger collision.
•	Collision layers.
•	Collision masks.
•	Collision events.
•	Spatial queries.
Keep collision detection independent of movement input.
Provide tests for overlapping, touching, separated, and filtered collision pairs.
Checkpoint:
•	Collision tests pass.
•	Trigger and solid collisions behave differently.
•	Collision masks work.
•	No unintended tunneling in the initial movement test cases.
Step 8.2 — Character movement
AI prompt:
Implement the initial character movement controller.
Support:
•	Four-direction movement.
•	Eight-direction movement.
•	Configurable movement speed.
•	Acceleration.
•	Deceleration.
•	Normalized diagonal movement.
•	Collision resolution.
•	Movement state.
•	Movement capability flags.
Create an interface for future jumping, swimming, climbing, and movement modifiers.
Do not tie movement directly to keyboard input.
Movement must receive abstract movement commands.
Checkpoint:
•	Movement respects collision.
•	Diagonal movement is normalized.
•	Speed is configurable.
•	Movement is deterministic under fixed simulation ticks.
Step 8.3 — Advanced movement capabilities
AI prompt:
Extend the movement system to support configurable movement modes.
Implement:
•	Walking.
•	Running.
•	Jumping.
•	Falling.
•	Swimming.
•	Climbing.
•	Slowed movement.
•	Temporary movement restrictions.
•	Movement modifiers.
•	Capability requirements.
Movement mode changes must be exposed through a documented interface usable by events and equipment.
Create isolated tests for each movement mode.
Do not implement game-specific jump physics as universal hardcoded constants. Make the parameters configurable.
Checkpoint:
•	Modes can be enabled and disabled.
•	Modifiers combine predictably.
•	Invalid transitions are rejected.
•	Existing movement tests remain successful.
________________________________________
Phase 9 — Tiles and maps
Step 9.1 — Tile definitions
AI prompt:
Implement tile asset definitions.
Support:
•	Tile ID.
•	Sprite reference.
•	Tile dimensions.
•	Visual properties.
•	Collision properties.
•	Terrain type.
•	Movement modifiers.
•	Layer classification.
•	Optional interaction properties.
Keep visual and collision definitions independently configurable.
Create sample tile assets.
Checkpoint:
•	Tile definitions save and load.
•	Missing sprite references are detected.
•	Collision properties validate.
Step 9.2 — Map data and rendering
AI prompt:
Implement the map data model and runtime renderer.
Support:
•	Configurable map dimensions.
•	Tile placement.
•	Multiple layers.
•	Visual ordering.
•	Collision layers.
•	Object placement references.
•	Map metadata.
•	Map serialization.
•	Map loading and unloading.
Optimize rendering by drawing only relevant visible map regions where practical.
Create a test map with multiple visual and collision layers.
Checkpoint:
•	Maps load correctly.
•	Layer ordering works.
•	Collision layers work.
•	Large maps do not require drawing every off-screen tile.
________________________________________
Phase 10 — Map pieces and world management
Step 10.1 — Reusable map pieces
AI prompt:
Implement reusable map piece definitions.
A map piece must support:
•	Tile layers.
•	Object placements.
•	Entry points.
•	Exit points.
•	Named connections.
•	Environmental settings.
•	Trigger placements.
•	Metadata.
Map pieces must be stored as definitions, not mutable shared runtime objects.
Checkpoint:
•	Map pieces save and load.
•	Connections validate.
•	Multiple instances can reference the same definition independently.
Step 10.2 — Complete world maps
AI prompt:
Implement the complete map assembly and world transition system.
Support:
•	Placing map pieces.
•	Connecting map pieces.
•	Validating connections.
•	Map coordinates.
•	Entry and exit transitions.
•	Named locations.
•	World-level object references.
•	Persistent runtime state.
•	Loading and unloading map sections.
Ensure that moving between map pieces does not lose character state or duplicate objects.
Checkpoint:
•	Two connected map pieces load.
•	Transitions preserve player state.
•	Invalid connections are detected.
•	Repeated transitions do not duplicate entities.
________________________________________
Phase 11 — Items and inventory
Step 11.1 — Item definitions and instances
AI prompt:
Implement the item definition and runtime item instance systems.
Support:
•	Unique item definitions.
•	Names and descriptions.
•	Icons and sprites.
•	Categories.
•	Value.
•	Weight.
•	Stack limits.
•	Maximum quantities.
•	Usable status.
•	Consumable status.
•	Equipment classification.
•	Quest-item classification.
•	Custom properties.
Separate item definitions from individual item instances.
Allow item instances to hold instance-specific state where required, such as durability or unique identification.
Checkpoint:
•	Item serialization.
•	Item definition lookup.
•	Item instance creation.
•	Stack validation.
•	Custom property handling.
Step 11.2 — Inventory subsystem
AI prompt:
Implement the reusable inventory subsystem.
Inventories must support configurable capacity restrictions:
•	Unlimited.
•	Maximum stack count.
•	Maximum item quantity.
•	Maximum weight.
•	Item category restrictions.
•	Per-item restrictions.
Support:
•	Add item.
•	Remove item.
•	Find item.
•	Count item.
•	Split stack.
•	Merge stack.
•	Transfer item.
•	Transfer quantity.
•	Change capacity limits.
Transfers must be atomic.
A failed operation must leave both inventories unchanged.
Implement event notifications for successful inventory changes.
Checkpoint:
•	Add and remove tests.
•	Weight calculations.
•	Stack limit tests.
•	Capacity changes.
•	Atomic transfer tests.
•	Partial transfer tests.
•	Inventory serialization.
Step 11.3 — Currency
AI prompt:
Implement configurable currency support.
Support:
•	One or multiple denominations.
•	Currency definitions.
•	Currency balances.
•	Currency transfers.
•	Currency addition and removal.
•	Currency limits where configured.
•	Conversion between denominations.
Allow games to represent currency as dedicated balances or ordinary item definitions.
Avoid hardcoding any specific currency name or denomination.
Checkpoint:
•	Addition and subtraction.
•	Conversion.
•	Insufficient funds.
•	Serialization.
•	Boundary conditions.
________________________________________
Phase 12 — Equipment and characters
Step 12.1 — Equipment definitions
AI prompt:
Implement the equipment definition system.
Support:
•	Weapons.
•	Armor.
•	Shields.
•	Accessories.
•	Clothing.
•	Custom equipment categories.
Include configurable equipment slots, requirements, statistics, weight, durability, visual references, and special effects.
Equipment definitions must be data-driven.
Checkpoint:
•	Definitions serialize.
•	Equipment slots validate.
•	Requirements validate.
•	Invalid equipment references are detected.
Step 12.2 — Equipment runtime
AI prompt:
Implement runtime equipment management.
Support:
•	Equip.
•	Unequip.
•	Swap.
•	Slot validation.
•	Character requirements.
•	Equipment-derived statistics.
•	Weight calculations.
•	Durability state.
•	Equip and unequip events.
Equipment changes must update derived character statistics consistently.
Ensure that equipment is not lost when an inventory transfer fails.
Checkpoint:
•	Equip and unequip.
•	Invalid slot handling.
•	Requirement handling.
•	Statistic recalculation.
•	Inventory integration.
Step 12.3 — Character definitions and runtime
AI prompt:
Implement the character definition and runtime systems.
Support:
•	Character identity.
•	Sprite and animation references.
•	Movement capabilities.
•	Base statistics.
•	Health.
•	Equipment.
•	Inventory.
•	Interaction capabilities.
•	AI control state.
•	Character availability.
•	Persistent runtime state.
Separate the character's definition from its runtime instance.
Provide interfaces for AI control and human control without implementing multiplayer yet.
Checkpoint:
•	Create characters from definitions.
•	Modify runtime statistics.
•	Equip characters.
•	Save and restore character state.
•	Verify character identity persists across map transitions.
________________________________________
Phase 13 — Interactions and containers
Step 13.1 — Interaction framework
AI prompt:
Implement a reusable interaction framework.
Support:
•	Interaction range.
•	Interaction direction.
•	Interaction availability.
•	Interaction prompts.
•	Interaction requirements.
•	Interaction targets.
•	Interaction events.
•	Multiple interaction types.
Characters must be able to interact with entities without knowing their concrete implementation classes.
Checkpoint:
•	Valid and invalid interaction ranges.
•	Multiple nearby objects.
•	Interaction restrictions.
•	Interaction events.
Step 13.2 — Chests and containers
AI prompt:
Implement the container subsystem using the existing inventory framework.
Support:
•	Container definitions.
•	Container runtime instances.
•	Container inventories.
•	Automatic collection.
•	Selective loot.
•	Two-way item transfer.
•	Locked containers.
•	Key requirements.
•	Persistent contents.
•	Opening state.
•	Opening animation references.
•	Interaction events.
The engine must expose the container contents to the future UI system through a stable interface.
Checkpoint:
•	Automatic collection.
•	Selective transfer.
•	Two-way transfer.
•	Failed transfer preservation.
•	Locked container behavior.
•	Persistent contents.
________________________________________
Phase 14 — Reputation, quests, events and triggers

Phase 14 is one coordinated gameplay-systems phase. Its milestones are deliberately
ordered so that event conditions and actions can use stable reputation and quest
contracts, and quest/reputation changes can publish notifications before the
general event interpreter and trigger system are implemented. Keep the existing
top-level phase numbering; do not create a new top-level phase or move Phases 15–24.

Step 14.1 — Reputation system
AI prompt:
Implement a data-driven reputation system that is independent of the event
interpreter.
Support:
• Stable faction, organization and individual relationship identifiers.
• Reusable reputation definitions with names, descriptions, default values,
  minimum/maximum bounds and configurable named levels.
• Independent runtime reputation values for an actor against each target.
• Set, increase, decrease, query and reset operations with clamping and validation.
• Configurable level thresholds and deterministic level lookup.
• Requirements that test minimum/maximum values or named levels.
• Typed notifications for value changes, level changes and threshold crossings.
• Serialization of runtime reputation state.
• Validation of definitions, identifiers, thresholds and references.
A value change must be distinguishable from a level transition. Notifications
must describe actual before/after values and levels; no-op changes emit none.
Publish notifications through an engine-owned domain notification interface.
Checkpoint:
• Multiple actors and targets remain independent.
• Bounds and thresholds work at exact boundary values.
• Value changes and level transitions are reported distinctly.
• Requirements can be queried without changing state.
• Save/restore preserves values and level lookup.
• Invalid definitions and references fail safely.

Step 14.2 — Quest system
AI prompt:
Implement a data-driven quest system on top of character, inventory, statistics
and reputation contracts. Do not make the quest system depend on the event
interpreter.
Support:
• Stable quest, step and objective identifiers, descriptions and categories.
• Available, active, completed, failed and abandoned states with validated
  transitions.
• Prerequisites and availability requirements, including quest state, inventory,
  statistics, reputation values and reputation levels.
• Multiple simultaneous quest instances and explicit actor/owner association.
• Ordered steps and objectives, configurable sequential or independent
  completion, optional branching and objective progress.
• Objectives for collection, defeat, interaction, dialogue, location, container,
  quest-state and reputation conditions.
• Explicit activation, progress, step completion, completion, failure and
  abandonment operations.
• Extensible reward handlers, initially items, currency, statistics and reputation.
• Typed notifications for quest and step lifecycle transitions.
• Runtime-created quests, steps and objectives.
• Serialization of mutable quest state, including runtime-created content.
Runtime-created quests and steps are owned by their runtime instance; they must
not mutate shared immutable asset definitions or the asset registry.
Checkpoint:
• Multiple quests progress independently for one actor.
• Requirements and prerequisites evaluate deterministically.
• Objectives and steps complete only once.
• Rewards are not duplicated by repeated notifications or restore.
• Runtime-created quests and steps survive save/restore.
• Notifications include stable IDs and before/after state.

Step 14.3 — Event and trigger data model
AI prompt:
Implement reusable event and trigger data models, conditions, action definitions,
variables, references, execution settings, serialization and validation.
Support:
• Ordered typed actions and nested AND, OR and NOT conditions.
• Typed event payloads and source/context references.
• Conditions for reputation values/levels, quest state, objective/step state,
  inventory, statistics, variables and world state.
• Action definitions with validated typed parameters and extensible action IDs.
• Trigger definitions with source filters, conditions, one-shot/repeatable policy
  and persistence settings.
• References to immutable asset definitions and runtime-owned definitions.
• Versioned serialization, schema validation and runtime definition creation.
Do not implement execution yet.
Checkpoint:
• Serialize and deserialize valid event and trigger definitions.
• Validate references and typed parameters.
• Reject malformed logical conditions and invalid trigger policies.
• Represent quest/reputation conditions without hard-coded gameplay classes.

Step 14.4 — Event interpreter
AI prompt:
Implement the runtime event interpreter using the Phase 14.3 data model and
registered action handlers.
Support:
• Sequential actions, conditions, branches, delays, variables, chaining,
  cancellation, completion notifications and structured errors.
• An extensible action registry; event data must never execute arbitrary C++.
• Actions to change reputation and activate, progress, complete, fail or abandon
  quests, including rewards.
• Actions to create runtime quests and add runtime steps/objectives.
• Actions to create, enable, disable and remove runtime triggers/events.
• Existing world, inventory, statistics, movement, audio and presentation
  actions through owning systems' public APIs.
• Limits for action count, nesting/chaining depth and queued executions.
Gameplay systems remain independent of the interpreter. It subscribes to typed
domain notifications; action handlers call owning systems through public APIs.
Queue notification-driven work rather than recursively executing event chains
inside state-change callbacks. Define deterministic ordering and error policy.
Checkpoint:
• Sequential, conditional, delayed and chained execution works.
• Events can change reputation and quest state.
• Events can create runtime quests and steps/objectives.
• No duplicate rewards or repeated completion side effects.
• Limits stop cycles such as reputation change → event → reputation change.
• Cancellation and failures leave systems valid.

Step 14.5 — Trigger system
AI prompt:
Implement trigger registration, matching, lifecycle and dispatch through the
event interpreter.
Support:
• Area entry/exit, interaction, item collection/use, container opening,
  entity defeat, location reached, timers, map load and game startup.
• Event completion and variable changes.
• Reputation value changes, level changes and threshold crossings.
• Quest availability, activation, step/objective completion, completion,
  failure and abandonment.
• Source and actor filters, conditions, one-shot/repeatable policies.
• Runtime-created triggers, including triggers attached to runtime-created
  quests or steps.
• Enabling, disabling, removing and persistent trigger state.
Triggers consume typed notifications and dispatch matching events through the
interpreter; they do not own gameplay state.
Checkpoint:
• Every trigger family has isolated tests.
• Filters and conditions select only intended actors/sources.
• One-shot triggers cannot fire again after successful dispatch.
• Repeatable triggers follow documented transition semantics.
• Runtime-created quest triggers work and restore correctly.

Step 14.6 — Reputation, quest and event integration
AI prompt:
Complete end-to-end integration across reputation, quests, events and triggers.
Demonstrate:
• A reputation threshold makes a quest available.
• An event changes reputation and causes a level/threshold notification.
• A quest step completes from an interaction, item, location or world event.
• Step completion dispatches a trigger and starts an event.
• An event creates a runtime quest and adds runtime steps/objectives.
• A runtime-created quest/step registers a trigger that dispatches an event.
• A quest reward changes reputation and can unlock another quest.
• Save/restore preserves reputation, quest progress, runtime-created content and
  trigger state without duplicating notifications or rewards.
Add integration tests for ordering, reentrancy, duplicate notifications,
failure handling, event cycles and persistence.
Checkpoint:
• End-to-end flows work without circular system ownership.
• All Phase 14 unit and integration tests pass.
• Existing tests remain green and the project builds.
• Documentation and progress records describe actual implementation.

Step 14.7 — Character experience and level progression
AI prompt:
Implement a reusable, data-driven experience and character-level progression
system that integrates with the existing character, statistics, quest, event,
trigger and save-game contracts.
Support:
• Independent experience and level state for every character, regardless of
  which character is currently controlled.
• Configurable experience awards from quests, combat, exploration, interactions,
  events and other gameplay systems through a stable progression API.
• Configurable level thresholds, maximum-level behavior, overflow handling and
  deterministic level advancement.
• Level-up rewards, including configurable statistic changes, skill points,
  abilities, items, currency or other registered reward types.
• Validation of progression definitions, thresholds, award values and reward
  references.
• Typed notifications for experience gained, level changes and rewards, with
  before/after values and stable character/definition identifiers.
• Event and trigger integration through notifications; the progression system
  must not call the event interpreter directly.
• Serialization and restoration of each character's experience, level and
  progression-related runtime state.
Experience and level definitions are reusable project data. Current values and
earned rewards belong to character runtime/save state. Repeated delivery or
restoration must not duplicate awards or level-up rewards.
Checkpoint:
• Characters progress independently, including inactive and companion characters.
• Awards from multiple gameplay sources use the same public progression API.
• Threshold boundaries, multiple-level gains and maximum-level behavior are
  deterministic and tested.
• Rewards are granted once and publish appropriate notifications.
• Events and triggers can react to progression notifications without circular
  dependencies.
• Save/restore preserves progression without duplicating awards or rewards.
• Invalid definitions and award requests fail safely.

Step 14.8 — Skill trees, abilities, spells and spell effects
AI prompt:
Implement reusable skill-tree, ability, spell and effect systems that integrate
with character progression, inventory, combat, interactions, events, triggers
and save-game persistence.
Support:
• Reusable definitions for skill trees, branches, nodes, abilities, spells and
  effects, each with stable identifiers, versioned data and validated references.
• Multiple configurable skill trees with ranks, branching paths, prerequisites,
  unlock requirements and optional costs such as skill points, statistics,
  items or currency.
• Prerequisites based on character level, statistics, other learned nodes,
  quests, inventory or game-defined conditions. Detect invalid references,
  impossible requirements and dependency cycles.
• Character-specific learned nodes and abilities, kept separate from reusable
  project definitions. Support passive abilities and activated abilities.
• Spells that can be learned permanently through skill-tree unlocks, quests,
  rewards or other game actions, as well as spells made available temporarily
  through items, events or other configured sources.
• Spell-use definitions for targets, range, requirements, resource costs,
  charges, cooldowns, duration and defined results. A spell may be used as an
  attack or weapon-like action, as a targeted ability, or to interact with a
  world object. Each use must return a defined, validated result.
• A reusable effect model for beneficial or harmful effects that apply
  immediately, over time or at configured intervals. Support duration,
  periodic actions such as damage/healing/resource changes, stacking,
  refreshing, replacement, dispelling, expiration and removal policies.
• A clear distinction between permanently learned abilities/spells and
  temporary active effects. Removing or expiring an effect must not remove a
  permanently learned ability.
• Typed notifications when abilities are learned/unlocked or effects are
  applied, changed, ticked, expired or removed. Notifications may activate
  events and triggers through the existing dispatch contracts; effects must
  not invoke the event interpreter directly.
• Shared result/effect contracts for spells, usable items and other object
  interactions where practical, so these actions do not require separate
  hardcoded execution paths.
• Serialization of learned skills, unlocked abilities, permanent spell access
  and active temporary effects, including deterministic remaining-duration
  handling after save/restore.
Define deterministic update ordering and safeguards against recursive
event/trigger chains caused by effect notifications.
Checkpoint:
• Skill-tree definitions validate prerequisites, branches, ranks, costs and
  references, and reject cycles or impossible unlock paths.
• Different characters can learn different skills from the same reusable tree.
• Permanent and temporary spell access behave distinctly and persist correctly.
• Spells support configured targeting, costs, requirements and meaningful
  success/failure results.
• Spells can be exercised as attacks and as interactions with world objects.
• Beneficial and harmful immediate, timed and periodic effects work with
  documented stacking, refresh, replacement and removal behavior.
• Effect lifecycle notifications can activate events/triggers without circular
  ownership or uncontrolled recursive execution.
• Save/restore preserves learned abilities and active effects correctly.
• Unit and integration tests cover progression, skill unlocks, spell use,
  effect timing, notifications, persistence and failure cases.

Step 14.9 — Crafting and object combination
AI prompt:
Implement a data-driven crafting and object-combination system using the
existing item, inventory, character, currency, event, trigger and save-game
contracts.
Support:
• Reusable recipe definitions with stable identifiers, descriptions,
  availability conditions and validation rules.
• Recipes that combine two or more input objects, with configurable required
  quantities, to produce one or more output objects and quantities.
• Optional tool or equipment requirements. A required tool may be consumed or
  retained according to the recipe definition.
• Optional costs including currency, resources or additional inventory items,
  with explicit quantities and consumption rules.
• Requirements based on character state, learned abilities, statistics,
  location, quest state or other registered conditions.
• A validation/query operation that reports missing inputs, tools, costs or
  unmet conditions without changing inventory or currency.
• Atomic crafting execution: validate every requirement first, then commit all
  input consumption, tool handling, costs and output creation as one operation.
  If any part fails, inventories, tools, currency and resources must remain
  unchanged.
• Defined handling for output capacity limits, duplicate inputs, multiple
  inventories and any configured failure or alternate outcomes.
• Typed success/failure notifications and integration with quests, events and
  triggers through existing notification contracts.
• Save/load support for any persistent crafting state; recipe definitions
  remain reusable project data and must not contain executable C++.
Checkpoint:
• Recipes can combine multiple input objects into multiple output objects.
• Tools can be required and either consumed or retained as configured.
• Optional currency/resource costs and recipe conditions validate correctly.
• Validation queries never mutate state.
• Successful crafting consumes and creates exactly the configured quantities.
• Failed crafting leaves all inventories, tools, currency and resources unchanged.
• Crafting notifications can progress quests and activate events/triggers.
• Unit and integration tests cover quantities, costs, tools, capacity limits,
  invalid recipes, atomic failure handling and persistence.
________________________________________
Phase 15 — Input and multiplayer
Step 15.1 — Input abstraction
AI prompt:
Implement the input abstraction layer.
Support:
•	Keyboard input.
•	Game controllers.
•	Input actions.
•	Configurable bindings.
•	Multiple input contexts.
•	Input reassignment.
•	Device connection and disconnection.
•	Player input profiles.
Separate input devices, human players, and characters.
Gameplay systems must receive abstract commands rather than reading SDL input directly.
Checkpoint:
•	Keyboard mapping.
•	Controller mapping.
•	Multiple input devices.
•	Reassignment.
•	Device disconnection.
Step 15.2 — Player and character assignment
AI prompt:
Implement the player management and character control assignment subsystem.
Support:
•	Human player registration.
•	Player removal.
•	Character assignment.
•	Character switching.
•	Direct control.
•	AI control.
•	Follow behavior.
•	Stay behavior.
•	Follow target selection.
Implement the two project requirements:
1.	Single-player required, with optional second player.
2.	Two-player required, allowing one human to control both characters.
When a second human leaves a two-player-required game, transfer the second character to configurable AI follow/stay behavior.
When a second human joins, assign the available character without resetting character state.
Checkpoint:
•	One player controls one character.
•	One player switches between two characters.
•	Follow/stay transitions work.
•	Second player joins.
•	Second player leaves.
•	No duplicated inventory or character state.
Step 15.3 — Cameras and split-screen
AI prompt:
Implement the camera and split-screen subsystem.
Support:
•	Independent cameras.
•	Camera following.
•	Camera boundaries.
•	Camera transitions.
•	Horizontal split-screen.
•	Vertical split-screen.
•	Configurable split layouts.
•	Camera-to-player assignment.
•	Dynamic split-screen activation.
Single-player gameplay must use one camera.
When two human players are active, the game must support separate camera views.
Ensure the renderer can draw multiple viewports without duplicating world state.
Checkpoint:
•	Single-camera mode.
•	Two-camera mode.
•	Horizontal division.
•	Vertical division.
•	Independent camera movement.
•	Dynamic activation and deactivation.
________________________________________
Phase 16 — UI and menus
Step 16.1 — Player-facing UI framework
AI prompt:
Implement the runtime UI framework.
Support:
•	UI screens.
•	UI elements.
•	Text.
•	Images.
•	Sprites.
•	Buttons.
•	Lists.
•	Selection.
•	Cursor.
•	Focus.
•	Keyboard navigation.
•	Controller navigation.
•	Screen transitions.
Keep player-facing UI separate from Dear ImGui editor interfaces.
Use data-driven layouts wherever practical.
Checkpoint:
•	Render UI screens.
•	Navigate using keyboard.
•	Navigate using controller.
•	Change screens.
•	Test UI scaling.
Step 16.2 — Inventory and equipment interface
AI prompt:
Implement the player-facing inventory and equipment screens using the existing inventory and equipment interfaces.
Support:
•	Item listing.
•	Item selection.
•	Item descriptions.
•	Quantities.
•	Weight.
•	Capacity.
•	Item use.
•	Item dropping.
•	Equipment slots.
•	Equipping and unequipping.
•	Item transfer.
The UI must never maintain its own separate copy of authoritative inventory state.
Checkpoint:
•	Display inventory.
•	Display equipment.
•	Use items.
•	Equip and unequip.
•	Update weight and capacity.
•	Handle rejected operations.
Step 16.3 — Standard menus
AI prompt:
Implement reusable menu definitions and runtime menu behavior.
Include:
•	Title menu.
•	New game.
•	Continue.
•	Load game.
•	Pause.
•	Settings.
•	Save game.
•	Game over.
•	Credits.
Menus must be configurable by individual games.
Support different menu backgrounds, animations, text, icons, selection sounds, and navigation settings.
Checkpoint:
•	Menu navigation.
•	Configurable options.
•	Controller support.
•	Screen transitions.
•	Menu state persistence where required.
________________________________________
Phase 17 — Dialogue and cutscenes
Step 17.1 — Dialogue system
AI prompt:
Implement the data-driven dialogue system.
Support:
•	Dialogue definitions.
•	Speakers.
•	Text.
•	Dialogue choices.
•	Conditional branches.
•	Variable checks.
•	Event references.
•	Portraits.
•	Text timing.
•	Dialogue completion.
Dialogue must be usable by events and NPC interactions.
Checkpoint:
•	Linear dialogue.
•	Multiple choices.
•	Conditional choices.
•	Event execution.
•	Dialogue serialization.
Step 17.2 — Cutscene and screen sequences
AI prompt:
Implement the sequence system for title screens, cutscenes, intros, endings, and credits.
Support:
•	Backgrounds.
•	Sprites.
•	Animated elements.
•	Text.
•	Timed transitions.
•	Audio references.
•	Dialogue.
•	Camera control.
•	Event references.
•	Input blocking.
•	Sequence completion.
A sequence must be data-driven and reusable.
Checkpoint:
•	Static title screen.
•	Animated title screen.
•	Multi-scene sequence.
•	Timed text.
•	Cutscene completion.
•	Skip behavior where configured.
________________________________________
Phase 18 — Audio runtime and saving

Step 18.1 — Audio backend and real-time foundation
AI prompt:
Implement the engine-owned audio interfaces and the initial SDL3 audio backend. Keep SDL types private to the backend. Define device lifecycle, audio format negotiation, real-time processing ownership, bounded command submission, and safe shutdown. The real-time callback must avoid file I/O, blocking operations, unbounded work, and general-purpose logging.
Checkpoint:
•	Initialize and shut down the audio device safely.
•	Play a generated test signal without depending on the rendering frame rate.
•	Verify commands can be submitted from the game thread.
•	Test invalid device/configuration and shutdown behavior.

Step 18.2 — Mixer, voices, and sample playback
AI prompt:
Implement audio mixing, voice management, and playback of processed sample assets. Support multiple simultaneous voices, music/effects/ambience/UI buses, per-voice and per-bus volume, panning, looping, play/stop/pause/resume, voice priority, and predictable voice limits. Keep sample storage and resource lifetime safe across the audio thread.
Checkpoint:
•	Play multiple samples simultaneously.
•	Control buses and individual voices.
•	Verify looping and playback lifecycle.
•	Verify voice exhaustion and resource release behavior.

Step 18.3 — Procedural synthesizer and instruments
AI prompt:
Implement basic procedural audio generation and reusable instrument presets. Support square/pulse, triangle, sawtooth, sine, and noise sources; ADSR envelopes; tuning; pulse duty cycle; and basic modulation such as vibrato. Provide a way to generate short game sound effects and preview instruments.
Checkpoint:
•	Create and play each basic waveform.
•	Play notes with configurable envelopes.
•	Save and reload instrument and sound-effect definitions.
•	Verify synthesis is deterministic where configured and does not allocate in the real-time callback.

Step 18.4 — Music sequencer and transport
AI prompt:
Implement the runtime music data model and sequencer. Support tracks, patterns, notes, instruments, tempo, time signatures, velocity, rests, reusable patterns, song arrangement, and loop regions. Sequenced tempo changes must preserve note pitch and remain independent from playback-rate changes.
Checkpoint:
•	Play a multi-track song.
•	Loop a defined section without unintended gaps.
•	Change tempo during playback while preserving pitch.
•	Stop, pause, and resume transport predictably.

Step 18.5 — Dynamic music, transitions, and processing
AI prompt:
Implement runtime music transitions and supported audio processing. Support immediate track switching, fades, crossfades, bar/loop-boundary synchronized switching, playback-rate and pitch changes, loop-region changes, and basic filters, delay/echo, reverb, distortion, and retro bit/sample-rate reduction. Keep processing parameters controllable at runtime.
Checkpoint:
•	Crossfade between two tracks.
•	Switch at a defined musical boundary.
•	Change tempo, volume, and supported effects during playback.
•	Verify transition cancellation and replacement behavior.

Step 18.6 — Gameplay and event integration
AI prompt:
Expose stable engine-owned audio commands to gameplay systems and the data-driven event interpreter. Support playing sound effects; starting, stopping, pausing, resuming, and switching music; changing tempo and loop regions; controlling audio buses; fading and crossfading; and changing supported effects. Define explicit behavior for repeated triggers and missing asset references. Keep editor dependencies out of the runtime.
Checkpoint:
•	Trigger sound effects from gameplay events.
•	Switch and fade music from map, scene, and gameplay events.
•	Change tempo based on a gameplay condition.
•	Validate missing and incompatible audio references.

Step 18.7 — Save-game system
AI prompt:
Implement the runtime save-game system.
Support saving and restoring:
•	Current map.
•	Character positions.
•	Character statistics.
•	Inventories.
•	Equipment.
•	Container contents.
•	Actor reputation values and relationship state.
•	Quest instances, statuses, completed steps/objectives and objective progress.
•	Runtime-created quest definitions, steps and objectives owned by those instances.
•	Event variables and persistent runtime event/trigger definitions and state.
•	Persistent world entities.
•	Game settings.
•	Multiplayer character state.
Separate save-game data from asset definitions.
Implement versioning and safe save-file writing.
Provide a migration interface for future save-format changes.
Checkpoint:
•	Save and reload a complete test game.
•	Preserve character state.
•	Preserve container state.
•	Preserve event state.
•	Detect corrupted save files.
•	Handle version mismatches.
________________________________________
Phase 19 — Common editor framework
Step 19.1 — Editor application foundation
AI prompt:
Implement the shared editor application framework using SDL3 and Dear ImGui.
Support:
•	Main application window.
•	Dockable panels.
•	Menus.
•	Toolbars.
•	Project loading.
•	Asset browser.
•	Property inspector.
•	Preview viewport.
•	File dialogs.
•	Logging panel.
•	Error panel.
•	Selection management.
•	Undo/redo infrastructure.
•	Shared asset serialization.
•	Editor configuration.
The editor framework must consume the same shared data models as the runtime.
Do not create separate editor-only versions of asset definitions.
Checkpoint:
•	Application launches.
•	Project opens.
•	Panels function.
•	Asset browser displays test assets.
•	Property changes save correctly.
•	Undo/redo works for a basic edit.
Step 19.2 — Machine-readable engine and asset capability registry
Objective: Define a discoverable, versioned description of the capabilities actually implemented by this RetroForge revision.
AI prompt:
Design and implement a machine-readable capability registry for RetroForge. The registry must describe, where supported by the current implementation:
•	Asset kinds and their stable identifiers.
•	Serialization formats, schema versions, required and optional fields, value types, constraints, and defaults.
•	Dependency types and semantic dependency roles.
•	Engine systems and the public operations they expose.
•	Import and export formats and supported media types.
•	Validation facilities and the diagnostics they can produce.
•	Capability maturity: implemented, partial, experimental, or planned.
•	Compatibility requirements and the RetroForge version or interface revision.
Use existing data models, codecs, API contracts, tests, and source code as the authority. Do not describe roadmap-only functionality as implemented. Prefer machine-readable data with human-readable documentation generated from or kept synchronized with it. Define how the registry is versioned and how consumers can discover it without launching a game.
Checkpoint:
•	Every currently implemented asset kind and capability in scope is represented accurately.
•	Partial, experimental, and planned features are clearly distinguished.
•	Registry entries identify the relevant schema/API version and dependencies.
•	Automated tests detect malformed or contradictory registry entries.
•	Documentation explains how tools and agents discover and interpret the registry.

Step 19.3 — Structured asset operations interface
Objective: Provide a stable programmatic interface for asset work that does not depend on automating editor UI interactions.
AI prompt:
Define and implement a documented, engine-consistent interface for supported asset operations. Where the underlying capability exists, expose:
•	Create and read asset definitions.
•	Update existing definitions while preserving persistent asset IDs.
•	Validate individual assets and their references.
•	Import and export supported asset formats.
•	Query asset metadata and dependencies.
•	Return structured results and stable machine-readable errors.
Use shared data models, serialization, validation, and dependency-resolution code. Do not create parallel implementations or bypass existing validation. Clearly report operations that are not yet supported rather than simulating success. Keep file-system access within the project's established path and safety rules. The interface may be a library API initially; do not require a command-line application unless justified by the existing architecture.
Checkpoint:
•	Supported operations and their input/output contracts are documented.
•	Operations use the same models and validation rules as the engine and editors.
•	Failures return structured, actionable diagnostics.
•	Existing asset IDs and unrelated project data are preserved during updates.
•	Unsupported operations are discoverable and explicitly reported.

Step 19.4 — AI agent task and dependency framework
Objective: Establish a consistent, reviewable task contract for coordinating specialized agents and tracking their outputs.
AI prompt:
Define the machine-readable task and handoff contract used by AI-assisted game production. Build on the versioned task format in docs/ai/TASK_FORMAT.md and docs/ai/schemas/task.schema.json. Support:
•	Stable task and game identifiers.
•	Task type, title, scope, priority, status, and required agent capabilities.
•	Explicit input references and expected output artifacts or asset IDs.
•	Task dependencies, readiness, blocked reasons, and dependency ordering.
•	Testable acceptance criteria and applicable validation steps.
•	Assigned role or agent, bounded attempts, revision requests, and completion evidence.
•	Change history and traceability from tasks to created or modified assets.
•	Detection of downstream tasks affected by changed inputs or assets.
Keep task dependencies distinct from asset dependencies. Do not let an agent overwrite shared assets or project data without the permissions defined by the workflow. Provide deterministic parsing and validation of task documents. This milestone establishes the contract and core support; it does not need to implement a fully autonomous multi-agent orchestrator.
Checkpoint:
•	Task documents validate against a versioned schema.
•	Invalid, missing, cyclic, and unresolved task dependencies are reported.
•	Task states and allowed transitions are documented and tested.
•	Inputs, outputs, acceptance criteria, and validation evidence are traceable.
•	Existing task examples conform to the current schema.

Step 19.5 — AI agent prompts and role definitions
Objective: Provide reusable prompts that constrain specialized agents to RetroForge's actual capabilities and common task contracts.
AI prompt:
Create and maintain a versioned prompt library under docs/ai/prompts/. Include role prompts for:
•	Game production orchestrator.
•	Game planner.
•	Project analyst and capability discovery.
•	Character designer.
•	Sprite artist.
•	Animation designer.
•	Map designer.
•	Item and equipment designer.
•	Quest designer.
•	Dialogue writer.
•	Event designer.
•	Audio designer.
•	Integration agent.
•	Validation agent.
•	Revision agent.
Each prompt must define the role's objective, required context and inputs, discovery steps, permitted actions, output format, dependencies, acceptance criteria, and handoff requirements. Prompts must require agents to consult the capability registry and current data/API contracts, distinguish implemented from planned functionality, preserve stable IDs, avoid inventing unsupported formats or fields, and report validation evidence and limitations. Include shared instructions for orchestration, quality review, and integration where they are not better expressed as role-specific prompts. Keep prompts concise enough to be usable, but precise enough to produce compatible deliverables.
Checkpoint:
•	Every listed role has a reusable prompt with a clear scope and output contract.
•	Prompts reference the authoritative project documentation and capability registry.
•	Prompts define how to handle unsupported requirements and blockers.
•	Prompt examples align with the task schema and existing asset contracts.
•	Prompts are version-controlled and reviewed when relevant engine interfaces change.

Step 19.6 — AI validation and revision workflow
Objective: Define a repeatable validation-feedback-revision loop for agent-produced content and task outputs.
AI prompt:
Implement the shared workflow that connects task completion to asset and project validation. Use existing validators wherever available and define structured integration points for future validators. Support:
•	Validation of task documents and declared outputs.
•	Asset schema, serialization, and reference checks.
•	Dependency and project consistency checks where supported.
•	Structured diagnostics with stable codes, severity, asset/task identity, file and field context, and actionable messages.
•	Mapping validation findings to the task or agent responsible for the output.
•	Revision requests that identify the failure and preserve valid work.
•	Revalidation of changed outputs and affected downstream dependencies.
•	Recording validation results and evidence in the task history.
Do not claim a check ran when no implementation exists. Report skipped or unavailable checks distinctly from passed checks. Avoid automatic broad rewrites; revisions should be limited to the defects identified unless a wider change is necessary and approved.
Checkpoint:
•	Validation results use a documented machine-readable format.
•	Passed, failed, warning, and unavailable/skipped checks are distinguishable.
•	Diagnostics identify the affected task, asset, file, and field where possible.
•	Revision requests can be traced to findings and subsequent fixes.
•	Changed outputs and affected downstream dependencies are revalidated.

Step 19.7 — Shared editor widgets
AI prompt:
Create reusable editor widgets for:
•	Asset selection.
•	ID display.
•	Image preview.
•	Animation preview.
•	Numeric properties.
•	Color selection.
•	Enumerations.
•	Reference lists.
•	Validation messages.
•	File selection.
•	Event selection.
•	Character selection.
•	Item selection.
Ensure widgets modify shared data models through controlled interfaces. Where appropriate, expose the same operations and metadata through the structured interfaces established earlier in Phase 19; widgets must not become a separate source of asset rules.
Checkpoint:
•	Widget values persist.
•	Invalid data is reported.
•	Asset references resolve.
•	Widgets work in a sample editor.
•	Widget behavior is consistent with shared models and validation contracts.
________________________________________
Phase 20 — Individual editors
These editors should use the common framework rather than independently implementing their own windowing, file handling, and asset management.
Step 20.1 — Asset manager
AI prompt:
Implement the asset manager editor.
Support importing, organizing, previewing, identifying, and validating project assets.
Include search, filters, asset categories, dependency inspection, and duplicate detection.
Checkpoint: Import and locate assets, preview files, detect duplicates, and validate references.
Step 20.2 — Sprite editor
AI prompt:
Implement the sprite editor.
Support image import, cropping, sprite-sheet region selection, transparency preview, origin adjustment, palette metadata, sprite IDs, and preview rendering.
Include a configurable grid and pixel-accurate zoom.
Checkpoint: Create, edit, save, and reload sprite definitions.
Step 20.3 — Animation editor
AI prompt:
Implement the animation editor.
Support frame selection, frame ordering, individual frame durations, playback preview, looping, one-shot playback, animation events, and directional animation sets.
Checkpoint: Build and preview animations and verify timing matches runtime playback.
Step 20.4 — Object editor
AI prompt:
Implement the entity/object editor.
Allow users to create object definitions and configure their components.
Support sprite, animation, collision, movement, interaction, health, inventory, and event references.
Include a preview and validation panel.
Checkpoint: Create and save multiple objects and verify they load into the runtime.
Step 20.5 — Item and equipment editors
AI prompt:
Implement item and equipment editors.
Support item definitions, descriptions, icons, categories, weight, value, stacking, consumable properties, weapon statistics, armor protection, equipment slots, and requirements.
Include an item preview.
Checkpoint: Create items, weapons, armor, and accessories and verify inventory/equipment integration.
Step 20.6 — Character editor
AI prompt:
Implement the character editor.
Support character appearance, directional animations, statistics, health, movement capabilities, starting equipment, starting inventory, and control configuration.
Include character preview.
Checkpoint: Create a character and spawn it in a test map.
Step 20.7 — Map piece editor
AI prompt:
Implement the map piece editor.
Support tile placement, multiple layers, collision editing, object placement, entry/exit points, connections, and event triggers.
Include a live preview and validation.
Checkpoint: Create and save reusable map pieces.
Step 20.8 — Complete map editor
AI prompt:
Implement the full map editor.
Support placing and connecting reusable map pieces, world navigation, map transitions, named locations, object persistence, and map-level settings.
Include connection validation and a world overview.
Checkpoint: Assemble a multi-section map and test transitions in the runtime.
Step 20.9 — Event editor
AI prompt:
Implement a visual event editor.
Support triggers, ordered actions, conditions, branches, delays, variables, event references, and validation.
Use a visual node or structured sequence interface.
The editor must generate the exact event data consumed by the runtime interpreter.
Checkpoint: Create an event, save it, load it, and execute it in the test game.
Step 20.10 — Dialogue editor
AI prompt:
Implement a dialogue editor.
Support speakers, text, portraits, choices, conditional branches, variables, and event references.
Include a dialogue preview and graph validation.
Checkpoint: Create a branching conversation and execute it in the runtime.
Step 20.11 — Screen and menu editors
AI prompt:
Implement screen and menu editors.
Support title screens, backgrounds, animated elements, text, music, transitions, buttons, and menu navigation.
Provide a visual preview.
Checkpoint: Create a title screen and a functional main menu.
________________________________________
Phase 21 — Game project manager
Step 21.1 — Game project definition
AI prompt:
Implement the game project manager.
Support:
•	Game identity and metadata.
•	Logical resolution.
•	Graphics settings.
•	Audio settings.
•	Player requirements.
•	Multiplayer configuration.
•	Starting map.
•	Starting characters.
•	Starting inventories.
•	Asset libraries.
•	Title screen.
•	Menus.
•	Save-game settings.
•	Game-specific rules.
Provide an interface for selecting assets and configuring references.
Checkpoint: Create and save two independent game projects using different settings.
Step 21.2 — Project dependency management
AI prompt:
Implement project-wide asset dependency management.
The project manager must determine which assets are referenced by the game and which assets are unused.
Support dependency reports, missing reference detection, unused asset reports, and dependency validation.
Do not delete assets automatically.
Checkpoint: Verify correct dependency reports for multiple test projects.
________________________________________
Phase 22 — Game building and packaging
Step 22.1 — Project validator
AI prompt:
Implement the complete pre-build project validation process.
Validate:
•	Project configuration.
•	Asset IDs.
•	Asset dependencies.
•	Sprites.
•	Animations.
•	Objects.
•	Items.
•	Equipment.
•	Characters.
•	Maps.
•	Map connections.
•	Events.
•	Dialogue.
•	Menus.
•	Starting conditions.
•	Multiplayer requirements.
•	Save configuration.
Generate structured diagnostics with file locations and asset IDs where possible.
Checkpoint: Invalid projects fail with useful diagnostics; valid projects pass.
Step 22.2 — Runtime asset conversion
AI prompt:
Implement conversion from editable project assets to runtime-ready formats.
Support:
•	Resource dependency resolution.
•	Sprite metadata.
•	Animation data.
•	Map data.
•	Entity definitions.
•	Item definitions.
•	Event data.
•	UI definitions.
•	Audio references.
Preserve stable IDs.
The compiled representation must be loadable by the runtime without requiring the editor or original JSON files.
Checkpoint: Convert a test project and load the converted resources into the engine.
Step 22.3 — Game package builder
AI prompt:
Implement the game resource packaging system.
Support:
•	Resource collection.
•	Asset conversion.
•	Archive generation.
•	Asset lookup.
•	Resource integrity checking.
•	Package versioning.
•	Missing-resource diagnostics.
The package must be readable by the game runtime.
Checkpoint: Package a test project and load all packaged resources.
Step 22.4 — Standalone Windows executable builder
AI prompt:
Implement the final Windows game build process.
The builder must:
1.	Load a game project.
2.	Validate the project.
3.	Resolve dependencies.
4.	Convert runtime assets.
5.	Package game resources.
6.	Build or select the appropriate runtime.
7.	Embed or link the resource package.
8.	Produce a standalone Windows executable.
9.	Generate a build report.
The resulting game must run without the editor, development project, or original asset folders.
Support configurable game metadata and application icon.
Do not assume that embedding assets automatically eliminates all external runtime dependencies. Verify the actual executable's dependency requirements.
Checkpoint:
•	Build a standalone game.
•	Copy it to a separate directory.
•	Run it without the source project.
•	Verify menus, maps, items, animations, and events work.
•	Verify missing resources are reported during development builds.
________________________________________
Phase 23 — Integration and demonstration games
Step 23.1 — First complete demonstration game
AI prompt:
Create a complete small top-down action-adventure demonstration using RetroForge.
The demonstration should include:
•	Title screen.
•	Main menu.
•	One player character.
•	Directional animations.
•	Multiple connected map pieces.
•	Collision.
•	Collectible items.
•	Inventory.
•	One weapon.
•	One armor item.
•	At least one enemy.
•	A chest using selective loot.
•	A door.
•	A scripted event.
•	A save point.
•	A complete standalone executable.
Do not add engine-specific shortcuts solely for this demonstration.
All content must use the existing editors, data formats, and engine interfaces.
Checkpoint:
•	Play from start to finish.
•	Collect items.
•	Use inventory.
•	Equip items.
•	Open chests.
•	Transition between maps.
•	Save and reload.
•	Build and run standalone.
Step 23.2 — Two-character demonstration
AI prompt:
Create a demonstration game using two playable characters.
Test:
•	One human controls both characters.
•	Switching control.
•	Follow behavior.
•	Stay behavior.
•	Resuming follow behavior.
•	Two humans controlling separate characters.
•	Horizontal split-screen.
•	Vertical split-screen.
•	Second player joining.
•	Second player leaving.
Test both single-player-required and two-player-required project configurations.
Checkpoint:
•	No lost character state.
•	No duplicated inventories.
•	No broken control assignments.
•	No invalid camera states.
•	Correct behavior after joining and leaving.
Step 23.3 — RPG demonstration
AI prompt:
Create a second demonstration game using the same engine but a different gameplay configuration.
Use an RPG-style presentation and demonstrate:
•	Character statistics.
•	Weight-based inventory.
•	Equipment restrictions.
•	Dialogue choices.
•	NPC interactions.
•	Multiple simultaneous quests with prerequisites and branching steps.
•	Quest objectives advanced by interactions, items, locations and world events.
•	Faction reputation with configurable levels and threshold-based quest availability.
•	Quest rewards that change reputation.
•	Events triggered by reputation and quest/step lifecycle notifications.
•	Events that create runtime quests and add runtime steps/objectives.
•	Runtime-created quest steps that register triggers and dispatch events.
•	Save/reload of reputation, quest progress and runtime-created quest content.
•	Event branching.
•	Shops or trading.
•	Turn-based combat if the required combat module has been implemented.
Do not change the engine architecture simply to imitate a specific existing game.
The purpose is to prove that the engine supports a different genre through configuration and reusable systems.
Checkpoint:
•	Both games use the same engine.
•	Both build independently.
•	Both use the shared editors and data formats.
•	No game-specific code leaks into shared engine systems.
________________________________________
Phase 24 — Release hardening
Step 24.1 — Stability and performance
AI prompt:
Perform a comprehensive engineering review of RetroForge.
Inspect:
•	Memory ownership.
•	Resource lifetime.
•	File handling.
•	Rendering performance.
•	Map performance.
•	Entity update performance.
•	Event execution.
•	Inventory integrity.
•	Save integrity.
•	Multiplayer state transitions.
•	Build reproducibility.
•	Dependency licenses.
•	Error handling.
Identify defects and performance bottlenecks.
Do not rewrite working modules unnecessarily.
Create a prioritized defect report and implement approved corrections.
Checkpoint:
•	Full build.
•	Full automated test suite.
•	Repeated startup/shutdown.
•	Long-running gameplay test.
•	Large-map test.
•	Repeated save/load test.
•	Multiplayer transition test.
Step 24.2 — Release packaging and documentation
AI prompt:
Prepare RetroForge for its first usable release.
Create:
•	Installation instructions.
•	Developer setup instructions.
•	Editor user guide.
•	Game creation guide.
•	Asset format reference.
•	Engine API reference.
•	Troubleshooting guide.
•	Third-party license inventory.
•	Release build configuration.
•	Example projects.
•	Final known-limitations document.
Verify the release build on a clean Windows environment.
The release must be independently usable without the development environment installed, subject to documented operating-system requirements.
Checkpoint:
•	Clean installation.
•	Editors launch.
•	Example game opens.
•	New game project can be created.
•	Example game compiles.
•	Standalone executable runs.
________________________________________
PART XII — TESTING AND QUALITY CONTROL
30. Required testing levels
Testing must be performed throughout development, not postponed until the engine is finished.
Level 1: Unit tests
Test individual classes and functions without launching the complete engine.
Examples:
•	Identifier generation.
•	Inventory calculations.
•	Weight limits.
•	Animation timing.
•	Collision calculations.
•	Map connection validation.
•	Event condition evaluation.
Level 2: Module integration tests
Test multiple classes working together.
Examples:
•	Sprite resource plus renderer.
•	Animation controller plus sprite renderer.
•	Movement controller plus collision system.
•	Character plus inventory.
•	Character plus equipment.
•	Chest plus inventory.
•	Trigger plus event interpreter.
Level 3: Application tests
Launch the actual engine or editor.
Examples:
•	Open a project.
•	Load a map.
•	Display a character.
•	Interact with a chest.
•	Switch characters.
•	Open a menu.
Level 4: Full game tests
Build and run a complete game.
Examples:
•	Start a new game.
•	Complete a map transition.
•	Collect an item.
•	Equip a weapon.
•	Complete an event.
•	Save and reload.
•	Complete the game.
31. Build verification commands
Use these as the standard baseline, adjusting preset names to match the actual CMake configuration.
powershell
cmake --preset windows-debug

cmake --build build/debug --config Debug

ctest --test-dir build/debug -C Debug --output-on-failure
Release verification:
powershell
cmake --preset windows-release

cmake --build build/release --config Release

ctest --test-dir build/release -C Release --output-on-failure
The actual output directories must be established by Phase 0 and documented in CMakePresets.json.
Use CTest for automated test execution.
32. Mandatory milestone gates
Never proceed to the next major phase if:
•	The current phase does not compile.
•	Existing tests are broken.
•	Public interfaces are undocumented.
•	Required files are missing.
•	Data formats are inconsistent.
•	A known blocking defect remains.
•	The progress log has not been updated.
A phase may be marked partially complete if the remaining limitations are explicitly documented.
________________________________________
PART XIII — DEVELOPMENT PROGRESS LOG
33. Progress log purpose
The progress log is one of the most important parts of the AI-assisted development process.
It allows a new AI model to understand the actual project state without relying on conversation history.
Maintain:
docs/PROGRESS_LOG.md
Every completed task must have an entry.
33.1 Required progress log format
Use the following structure:
markdown
# RetroForge Development Progress Log

## Current Project Status

Project version:
Current phase:
Current milestone:
Last successful build:
Last successful test run:

## Current Architecture

Brief description of implemented modules.

## Completed Milestones

### Milestone ID:
Name:
Date:
Status:

Files created:
- ...

Files modified:
- ...

Public classes/interfaces added:
- ...

Dependencies added:
- ...

Tests added:
- ...

Build results:
- ...

Test results:
- ...

Known limitations:
- ...

Git commit:
- ...

## In-Progress Work

Task:
Objective:
Current implementation status:
Files involved:
Remaining work:
Known problems:

## Known Defects

| ID | Description | Severity | Affected module | Status |
|---|---|---|---|---|

## Outstanding Architectural Decisions

Decision:
Available alternatives:
Recommended choice:
Reason:
Affected modules:

## Interface Changes

Previous interface:
New interface:
Reason:
Affected consumers:
Migration requirements:

## Next Recommended Milestone

Milestone:
Objective:
Prerequisites:
Expected files:
Acceptance criteria:

## Instructions for the Next AI Agent

Specific instructions and warnings.
33.2 Required AI progress report
Every AI coding session must finish by providing a report in this format:
text
TASK IDENTIFICATION:
PHASE:
MILESTONE:
STATUS: COMPLETE / PARTIAL / BLOCKED

SUMMARY:

FILES CREATED:

FILES MODIFIED:

CLASSES ADDED:

FUNCTIONS ADDED:

PUBLIC INTERFACES:

DEPENDENCIES:

BUILD COMMANDS EXECUTED:

BUILD RESULTS:

TESTS EXECUTED:

TEST RESULTS:

KNOWN LIMITATIONS:

KNOWN DEFECTS:

ARCHITECTURAL DECISIONS:

INTERFACE CHANGES:

GIT COMMIT:

RECOMMENDED NEXT STEP:

INSTRUCTIONS FOR NEXT AI:
The AI must also update PROGRESS_LOG.md in the repository.
The report should contain actual results, not assumed results.
________________________________________
PART XIV — PERIODIC ARCHITECTURAL REVIEW
34. AI project review prompt
After every three to five completed milestones, or whenever a major interface changes, give a new AI model the following review prompt.
Master project review prompt
You are acting as the senior software architect reviewing RetroForge.
RetroForge is a modular C++20 game development platform for creating configurable 16-bit-style 2D games for Windows.
Your task is to review the actual implementation and determine whether the project is developing consistently with its architecture.
Read:
•	README.md
•	docs/ARCHITECTURE.md
•	docs/API_CONTRACTS.md
•	docs/DATA_FORMATS.md
•	docs/PROGRESS_LOG.md
•	Relevant source code.
•	Relevant test files.
Review the following areas:
1.	Architectural consistency.
2.	Module independence.
3.	Circular dependencies.
4.	Shared interface consistency.
5.	Data model consistency.
6.	Serialization compatibility.
7.	Memory ownership.
8.	Resource lifetime.
9.	Error handling.
10.	Test coverage.
11.	Performance concerns.
12.	Windows compatibility.
13.	Future multiplayer compatibility.
14.	Editor/runtime compatibility.
15.	Standalone packaging compatibility.
Identify:
•	Completed functionality.
•	Incomplete functionality.
•	Duplicate functionality.
•	Incompatible interfaces.
•	Architectural weaknesses.
•	Missing abstractions.
•	Unnecessary complexity.
•	Future integration risks.
Do not automatically rewrite the project.
Produce a prioritized review report.
For each recommended modification, explain:
•	The problem.
•	Why it matters.
•	Which files are affected.
•	Whether the modification breaks existing interfaces.
•	Which tests must be added or modified.
•	Which future milestones must change.
Then review the remaining development roadmap.
Recommend specific changes to future prompts where necessary.
The goal is to improve the architecture without unnecessarily replacing working code.
________________________________________
PART XV — FINAL PROJECT ACCEPTANCE CRITERIA
35. Minimum usable release
RetroForge should not be considered a usable first release until all of the following are demonstrated.
Development environment
•	 Project builds on Windows.
•	 Editors launch independently of the runtime.
•	 Project manager creates game projects.
•	 Assets can be imported and organized.
•	 Assets can be created and edited.
•	 Asset references validate.
•	 Data can be saved and reloaded.
Graphics and world
•	 Pixel-perfect rendering.
•	 Sprite rendering.
•	 Animation timing.
•	 Tile rendering.
•	 Collision.
•	 Map pieces.
•	 Complete connected maps.
•	 Map transitions.
Gameplay
•	 Character movement.
•	 Character statistics.
•	 Items.
•	 Currency.
•	 Inventory restrictions.
•	 Dynamic inventory capacity.
•	 Weapons.
•	 Armor.
•	 Equipment.
•	 Chests.
•	 Interactions.
•	 Events.
•	 Triggers.
•	 Dialogue.
•	 Save/load.
Player experience
•	 Title screens.
•	 Main menus.
•	 Inventory menu.
•	 Equipment menu.
•	 Pause menu.
•	 Keyboard controls.
•	 Controller controls.
Multiplayer
•	 Single-player-required configuration.
•	 Two-player-required configuration.
•	 One human controlling two characters.
•	 Character switching.
•	 Follow behavior.
•	 Stay behavior.
•	 Two-human gameplay.
•	 Split-screen.
•	 Dynamic player joining.
•	 Dynamic player leaving.
Compilation
•	 Project validation.
•	 Asset dependency resolution.
•	 Runtime data conversion.
•	 Resource packaging.
•	 Standalone executable generation.
•	 Independent execution without source assets.
Demonstrations
•	 One complete action-adventure game.
•	 One complete RPG-style game.
•	 Both games use the same engine.
•	 Neither requires game-specific engine modifications.
________________________________________
PART XVI — LONG-TERM EXPANSION
36. Features intentionally deferred
The following remain outside the first usable release. Some are now explicitly
planned as later roadmap work (including Phase 14.7–14.9); their inclusion here
means they are deferred from the initial release, not unplanned or abandoned:
•	Advanced enemy AI.
•	Pathfinding.
•	Turn-based combat.
•	Real-time combat variations.
•	Advanced RPG statistics and character progression beyond the initial statistics foundation.
•	Skill trees, abilities and spell/effect systems.
•	Quest management and advanced quest tooling.
•	Shop systems.
•	Crafting and object-combination systems.
•	Advanced status-effect behaviour.
•	Procedural map generation.
•	Weather systems.
•	Day/night cycles.
•	Advanced lighting.
•	Particle effects.
•	Localization.
•	Mod support.
•	Networking and online multiplayer.
•	Advanced editor plugins.
•	Visual scripting extensions.
These should be implemented as additional modules after the core architecture is proven.
37. Long-term architectural objective
The ultimate goal is a reusable game development environment in which creating a new game primarily involves:
1.	Creating a game project.
2.	Defining game rules.
3.	Creating or importing assets.
4.	Creating characters, objects, and items.
5.	Building map pieces.
6.	Connecting map pieces.
7.	Creating events and dialogue.
8.	Configuring menus and screens.
9.	Configuring player requirements.
10.	Testing the game.
11.	Compiling the game.
The game engine should provide the underlying functionality without requiring developers to rewrite the same systems for every new project.
The success criterion for RetroForge is not simply that it can create one Zelda-style game. It is that it can create multiple substantially different games using the same engine, editors, data standards, and compilation system.
