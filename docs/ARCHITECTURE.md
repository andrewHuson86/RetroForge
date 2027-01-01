# RetroForge Architecture

## Foundation milestone (Phase 0.1)

RetroForge is a modular C++20 game-development system. Shared data and utilities
are consumed by the engine, editor tools, and runtime without making the engine
depend on editor applications.

Initial build targets:
- RetroForge::Core — shared foundational library.
- RetroForge::Engine — engine library; depends on Core.
- RetroForge::EditorFramework — editor-facing framework; depends on Core.
- retroforge_runtime — minimal executable; depends on Core and Engine.
- retroforge_tests — foundation tests; links the project libraries.

The editor framework is intentionally not linked into the runtime. SDL3 rendering,
input, audio, window creation, and Dear ImGui integration are deferred until their
implementation milestones. The foundation introduces no rendering behavior.

## Phase 1.1 — Shared core types and identifiers

The shared core library now provides:
- Result and structured error types.
- A logging sink interface without a concrete global logger.
- UUID-shaped asset identifiers, distinct entity identifiers, and semantic version identifiers.
- 2D integer/floating vectors, rectangles, axis-aligned bounding boxes, and RGBA colors.
- Small shared classification enums.

The core module remains independent of SDL3, editor code, and platform-specific
APIs. Asset ID generation uses the standard library random source; identifiers
can be parsed, formatted, compared, and hashed.

## Phase 1.2 — File and resource utilities

The shared core provides portable filesystem operations through `FileSystem`: text-file reads and writes, atomic replacement, directory creation and sorted enumeration, lowercase extension detection, relative resolution, and project-root-constrained resource resolution. The API reports operational failures using the existing `Result` and `Error` contracts. It uses the C++ standard library and platform-specific replacement behavior only where needed for atomic writes.

## Phase 2.1 — Shared asset model

The shared core now defines a common asset metadata and definition contract.
Definitions carry stable IDs, an asset kind, schema version, display name,
description, and explicit dependency references. Metadata is validated before
registration. The asset registry owns immutable-facing definition objects,
supports ID lookup and deterministic enumeration, and rejects duplicate IDs.

Definitions are deliberately distinct from runtime instances: this milestone
does not create entity instances or hold mutable gameplay state. A
format-independent codec interface establishes the serialization boundary.

## Phase 2.2 — JSON serialization

The shared core implements `JsonAssetDefinitionCodec` for a versioned JSON
metadata envelope. The codec validates required fields, types, identifiers,
schema numbers, dependency references, and codec/asset kind compatibility.
Unknown members are ignored for additive forward compatibility, while
unsupported envelope versions fail explicitly.

The current asset definition contract contains common metadata only, so this
milestone does not invent a typed payload representation. The codec round-trips
all common metadata and returns structured errors for malformed or invalid
documents. Schema migration and concrete typed payloads remain future work.


## Phase 2.3 — Asset dependency and reference resolution

The shared core resolves the complete registered asset graph. A deterministic
depth-first traversal validates that every referenced asset exists, detects
directed dependency cycles, and produces a dependency-first load order. Asset
IDs provide stable tie-breaking for independent assets and dependency edges.

Resolution does not mutate the registry. Missing references include the
referring asset, missing target, and semantic role; cycle diagnostics provide
a closed ID path. When the graph is invalid, no load order is returned, so
callers cannot accidentally treat a partial traversal as a safe load sequence.
`AssetRegistry` remains externally synchronized and must not be mutated during
resolution.

## Phase 3.1 — Common validation system

The shared core provides a reusable validation layer for asset-level and
project-wide rules. Validators return structured messages rather than stopping
at the first failure. Results aggregate informational messages, warnings, and
errors; warnings remain non-blocking, while any error prevents compilation.

Object validators inspect one asset definition. Project validators inspect the
asset registry as a whole. A common runner executes both categories and
aggregates their output. Diagnostics can include stable codes, asset IDs, file
paths, field paths, and object types, and can be rendered as readable text.
The framework defines the extension points; concrete validation rules for
future asset types are added alongside those types.


## Phase 3.2 — Built-in validation rules

The shared core now includes reusable built-in validators for common asset metadata
and project dependency integrity. The metadata validator reports independent
field-level errors rather than stopping at the first invalid field. The
project-level dependency validator uses the shared dependency resolver to report
missing targets and cycles with source-asset context. Both integrate directly
with the Phase 3.1 validation runner and do not mutate asset definitions or the
registry.


## Phase 3.3 — Validation profiles

Validation execution can be tailored to a workflow with `ValidationProfile`.
Profiles configure individual diagnostics by their exact stable code, allowing
a rule to be disabled or its severity to be overridden without coupling rule
implementations to editor, runtime, or build policy. Unconfigured diagnostics
retain their original severity and remain enabled.

The editor profile presents missing dependency targets and dependency cycles
as warnings while users are editing. Runtime and build profiles retain the
validators' original severities, so dependency-integrity failures remain
blocking. Existing runner calls use the strict build profile for backward-
compatible behavior; callers can pass an explicit profile when needed.


## Phase 4.1 — Window and rendering foundation

The engine now owns the SDL3 boundary through \`WindowSystem\`. It initializes
the SDL video subsystem, creates a configurable window and renderer, exposes
quit/resize events, and clears/presents frames. The runtime launcher exercises
this lifecycle with a small visible window and a clean close path.

SDL3 is linked privately by the engine; SDL headers do not appear in the
public window-system API. The shared core and editor framework remain
independent of SDL. This milestone establishes the platform and presentation
loop only: logical-resolution scaling, pixel-perfect presentation, textures,
sprites, input abstraction, frame timing, and rendering layers remain future
work.


## Phase 4.2 — Pixel-art rendering

The engine's `PixelArtRenderer` renders into a fixed-size RGBA render target,
independent of the physical window dimensions. At presentation time it queries
the renderer's current output size, computes a centered aspect-preserving
destination rectangle, clears the unused output area to black, and presents
the logical image with nearest-neighbor sampling. Integer scale factors are
preferred when they fit; if the output is smaller than the logical image,
fractional scaling is used to keep the image visible without cropping.

Draw commands are queued per frame and sorted by ascending layer, preserving
submission order within a layer. The initial command set contains solid
rectangles and texture-backed sprites with source rectangles, destination
rectangles, RGBA tint/opacity, and alpha blending. The renderer has no camera
or entity-system dependency. Textures are currently created from caller-owned
RGBA8 pixel data and owned by the renderer; persistent image loading, caching,
and sprite asset definitions were added in Phase 5.

The runtime launcher demonstrates a fixed 320 × 180 logical canvas, layered
colored rectangles, and a generated transparent test sprite. Resizing the
window changes only the presentation rectangle; it does not change logical
coordinates or stretch pixels non-uniformly.


## Phase 4.3 — Input and frame timing

`WindowSystem::poll_events` is the only SDL event loop. It translates physical
key positions (scancodes) to `Key` values and reports focus loss. `InputState`
maps keys to actions and has no SDL dependency. `FixedStepClock` turns elapsed
time into fixed 60 Hz steps. Rendering still happens once per loop iteration,
without interpolation.

## Phase 15.1 — Input abstraction

`InputState` maps device controls to actions through bindings. `InputProfile`
holds a player's bindings per context, and `InputSystem` routes devices to
players. None of them uses SDL or knows about characters; only `WindowSystem`
translates SDL events. Human players and character assignment are Phase 15.2.

## Phase 5.1 — Resource manager

`ResourceManager` in the engine decodes PNG files with SDL and hands RGBA8 pixels
to the renderer, which still owns the textures and does all drawing. `ResourceId`
is independent of resource kind, so audio, font and animation loaders can share it.

## Phase 5.2 — Sprites

`SpriteDefinition` and its JSON codec live in shared core so editors can use them
without SDL. The engine's `make_sprite_command` combines a definition with a
loaded texture. The renderer only draws commands.

## Phase 6.1 — Animation definitions

`AnimationDefinition`, its validators and JSON codec live in shared core and have
no SDL dependency. Timing is stored in whole milliseconds, independent of the
simulation step. Playback belongs to the engine (6.2).

## Phase 6.2 — Animation playback

`AnimationController` is in the engine and has no SDL dependency. It holds a
shared, immutable definition and yields sprite IDs; the game resolves and draws
the sprite. It reads no clock: the caller passes simulation time.

## Entity management (Phase 7.1)

- `EntityManager` (engine) owns one world's runtime entities. It has no SDL,
  component or rendering dependency.
- IDs increase in creation order and are never reused. `find` returns null for a
  stale ID; changing or destroying one fails with `entity.not_found`.
- `update` visits active entities in creation order. Entities created during an
  update are first visited by the next. Activation changes apply at once.
- Destruction requested during an update removes the entity when the update ends.
- The single destroy handler is where 7.2 releases components.

## Components (Phase 7.2)

- `ComponentManager` (engine) stores components beside `EntityManager` and takes
  its destroy handler, so entities do not know about components.
- Custom types derive from `Component` and are registered with a unique name.
  Built-in types use the same path (`register_built_in_components`).
- Components reach their owner and siblings through `ComponentContext`, and
  other services through IDs or callbacks.
- Updates are by entity creation order, then component attachment order.
  Attachments first update next time; removals are applied after the update.
  Per-update results are cleared by `on_update_start`, even when inactive.
- Built-in components hold data, except animation playback. The registered name
  is not yet serialized.

## Collision (Phase 8.1)

- `CollisionSystem` (engine) sits beside the managers, with no input, movement or
  SDL dependency. Its only state is the previous pairs.
- Detection is discrete in `update`. Movement must use `sweep` to avoid
  tunnelling; blocking and sliding belong to Phase 8.2.
- Every pair is compared. Add a spatial index when entity counts require it.

## Character movement (Phase 8.2)

- `MovementSystem` (engine) sits beside `CollisionSystem`. `MovementComponent`
  holds data only; commands keep input and AI out of the system.
- A system rather than `Component::update`, because movement needs collision
  queries and a fixed resolution order.
- Axis-by-axis resolution gives sliding and exact contact without normals. At a
  convex corner x resolves first.
- Modes and effects (8.3) are data on `MovementComponent`; `MovementSystem`
  validates changes and runs their timers on the fixed step, so no other system
  has to tick them.
- Perspective belongs to the system, since it describes the game, not a mover.
- Swim and climb areas are triggers until tiles exist (phase 9).

## Phase 8 review: left as is

- Every collision query compares all colliders, and movement queries several
  times per mover per step. Add a spatial index when entity counts require it.
- A jump or run is not resumed after landing; running is requested again.
- A top-down jump can be cut short by requesting `falling`, then `walking`.
- `sweep` is one straight line; movement resolves x, then y.

## Tile definitions (Phase 9.1)

- `TileDefinition` and its codec are in shared core. Capability bits moved there;
  `engine::movement_capability` is now an alias.
- Movement modifiers map to a `MovementEffect` (source `tile`), not a
  `MovementModifier`: they are data, and entering a tile replaces the last one.
- Swim and climb tiles map to a trigger collider plus `MovementAreaComponent`.
- `engine/tile.hpp` does these mappings. Creating entities and applying or
  removing effects belongs to the map (9.2).

## Map data and rendering (Phase 9.2)

`core::MapDefinition` is the data; `engine::Map` is one loaded instance.

- **Order:** layers draw by `depth`, then list order, on render layer
  `int(depth)`. `TileData::layer` does not affect a placed tile; it is a default
  for tools that place tiles.
- **Collision layers:** only they create colliders, movement areas and effects.
  Each collider is an entity. Adjoining copies of a whole-tile collider in one
  layer are merged into rectangles. Map colliders are `fixed`, so
  `CollisionSystem` never compares two of them.
- **Effects:** `Map::apply_tile_effects` runs before each movement step. It reads
  the cell at the mover's collider center, or just under its feet when walking
  or running in side view. The topmost collision layer with an effect wins.
  Jumping and falling movers get none. `unload` removes the effect.
- **Culling:** only cells near the view are visited.

Left as is:

- Queries, sweeps and collision events are still linear in the number of
  colliders. Maps with many separate collidable cells need a spatial index.
- A higher tile without an effect (a bridge) does not cancel the effect or
  movement area of a tile below it.
- Cells cannot be edited while a map is loaded.

## Phase 9 review: left as is

The Phase 9.2 limits above still apply. Also:

- The launcher does not show the sample map: there is no tileset image yet, and
  no code that loads project assets. Map drawing is covered by headless tests
  only and has not been checked by eye.
- A `Map` sits at the world origin, and `apply_tile_effects` and `unload` act on
  every mover's `tile` effect. Use one loaded `Map` per movement system until
  Phase 10.2 adds placement.
- `TileData::interaction` is stored but nothing acts on it yet.
- The layer ordering test checks the order tiles are resolved in, not pixels.


## Reusable map pieces (Phase 10.1)

- `MapPieceDefinition` is immutable shared data; a world instance owns its
  placement and mutable runtime state and references the definition by AssetId.
- Tile layers and object placements reuse the Phase 9 map value types.
- Entry/exit points are named local pixel positions. Named connections validate
  their local exit and entry references. Triggers have named, bounded local
  rectangles and action identifiers; environment settings are string pairs.
- World assembly and transitions are described below.

## World maps (Phase 10.2)

- `core::WorldData` places named piece instances at world pixel positions, with
  one-way connections, named locations and object references. `validate_world`
  checks it against the asset registry. Pieces may not overlap.
- `engine::World` keeps one section loaded, using `Map` with an origin. Leaving a
  section removes its colliders and deactivates its object entities, so their
  components persist per instance. Destroyed objects are not spawned again.
- A transition only moves the player's transform. Exits are taken by name
  (`take_exit`); detecting that a player reached one is left to the caller.
- The connections inside a piece definition are authoring data pairing its own
  exits and entries. `World` follows only `WorldData::connections`.
- `validate_world` does not check tile assets; `MapReferenceValidator` (maps and
  map pieces) does, and `World` fails a transition that cannot load them.
- A saved world asset and codec are required before the map editor (Phase 20)
  and are to be added with it. Also not provided: persistence after `close`
  (saving is Phase 18.7).

## Items (Phase 11.1)

- `core::ItemDefinition` is immutable project data. `find_item_definition`
  looks one up in the asset registry.
- `engine::ItemInstance` is one item or stack: its own ID, the definition ID,
  quantity and optional durability. `validate_item_instance` checks it against
  its definition.
- `max_quantity` applies to each inventory on its own.

## Inventory (Phase 11.2)

- `engine::Inventory` holds item stacks and reads definitions from the asset
  registry. Operations build the new contents, check every restriction and only
  then commit, so a failure changes nothing. It cannot be copied.
- Limits that the current contents exceed are rejected.
- `transfer` moves a whole stack as it is. `transfer_quantity` fills the
  destination's stacks first, so a fully merged stack loses its identity.
- One listener gets the stacks before and after each successful change. In a
  transfer both inventories are committed before it runs.
- Any inventory holds at most `max_inventory_stacks` (65536) stacks.

## Currency (Phase 11.3)

- `core::CurrencyDefinition` lists denominations (game-chosen names, values in
  base units, one of value 1) and an optional balance limit.
- `engine::Wallet` holds dedicated balances in base units, with optional
  per-owner limits. A failed operation changes nothing. It cannot be copied.
- A denomination can instead be an item, named by a `denomination.<id>`
  dependency. Such coins are held, moved and limited by `Inventory`.
  `currency_item_value` totals them and `exchange_currency_items` converts them
  exactly, using `Inventory::exchange`, which needs two different items. There is
  no payment with change.
- Breaking an amount into denominations takes the largest first, which is exact
  but not always the fewest coins.

## Phase 11 review decisions

- Payment with automatic change from coin items is deferred until shops need it.
  `Wallet` already pays any amount exactly.
- Item instances get no codec of their own until something saves one outside an
  inventory.
- Custom game-defined inventory restrictions (`README.md` section 12) are not
  provided yet. Revisit with events (Phase 14).

## Equipment definitions (Phase 12.1)

`EquipmentDefinition` and `EquipmentLayout` are shared-core assets. The
definition adds wearing rules to an item and names it by dependency, so items
stay independent of equipment. `ItemData::equipment` is the category, and weight
and durability stay on the item, so no value is stored twice. Slots and
categories come from the layout; the engine hardcodes none. Requirement and
statistic names are free until characters define attributes (Phase 12.3).
Effects are data only. `EquipmentReferenceValidator` checks references across
assets.

## Equipment runtime (Phase 12.2)

`engine::Equipment` holds what one wearer has on, one unit per layout slot. It
moves units to and from an `Inventory` as a friend, so both sides change together
or not at all. Requirements compare with the wearer's own attributes, not ones
raised by equipment, so removing one item never invalidates another. Totals are
derived on demand. Broken items add weight but no statistics. Effects are still
not run.

Inventory limits (weight and quantity per owner) do not count worn items.

## Characters (Phase 12.3)

`core::CharacterDefinition` holds starting values; `engine::Character` is one
runtime instance with its own ID, inventory and equipment. Equipment
requirements use base statistics, and `statistics()` adds equipment modifiers.
An entity refers to a character with `CharacterReferenceComponent`, so map
sections never own character state.

`Character::restore` builds a new object, so a bad save changes nothing. It
rejects an item instance that is both worn and held. Listeners are not saved.

`CharacterController` supplies movement commands for one `CharacterControl`
source. Assigning players to characters is left to multiplayer (Phase 15).

## Phase 12 review: decisions

- Character event references arrive with events (Phase 14); there is nothing for
  them to name before that.
- `Inventory::add` stays unaware of worn items. An instance ID is not checked
  across inventories either, so the caller keeps it unique.
  `Character::serialize` still refuses an instance that is both worn and held.
- `HealthComponent` and `StatisticsComponent` are not synchronised with
  `Character`, which owns a character's values. An entity with a
  `CharacterReferenceComponent` should be read through its `Character`.

## Phase 12 review: left as is

- One asset cannot fill two dependency roles (a rule of `AssetMetadata`), so a
  character cannot name one animation as both `animation.idle` and
  `animation.walk`.
- `Equipment::definition_for` scans the registry on every lookup. Add an index
  when asset counts require it.

## Interactions (Phase 13.1)

`InteractionSystem` (engine) lets a `Character` act on any entity with an
`InteractionComponent`, so neither side knows the other's class. The component
is its first `Interaction` plus `additional` ones, which keeps the earlier
`action`, `range` and `enabled` fields. Action names are free and must be in the
character's `interactions`.

Distance is between collider centres (else positions). `must_face` uses the
caller's facing vector, since movement stores none that survives stopping.
Requirements compare with total statistics, equipment included, and required
items must be in the inventory; nothing is consumed.

`interact` reports success to the target's `EventReceiverComponent` (which gets
the actor) and one system listener. It runs no behaviour itself. The event
system (Phase 14) can subscribe there.

Limitations: every query visits all entities, walls do not block range, and
`TileData::interaction` is still not acted on. The component is not serialized.

## Containers (Phase 13.2)

`core::ContainerDefinition` holds starting contents, capacity, lock and
collection rules, and names its key, sprite and opening animation by dependency.
`engine::Container` is one runtime instance with its own ID and `Inventory`. An
entity refers to it with `ContainerReferenceComponent`, so contents and state
outlive map sections; the game owns and saves containers.

UI reads `contents()` and subscribes to contents and state changes. It moves
items only through `take`, `put` and `collect_all`, which need an open
container. Each transfer of a stack is atomic. `collect_all` takes as many units
as fit and leaves the rest.

`open_container` runs the `open` interaction through `InteractionSystem`, unlocks
with the opener's key, opens and, if the definition says so, collects. The
interaction is reported before the container changes, so its handler and
listener must not change the container or the opener's inventory. State changes
are reported by the container's own listener.

Limitations: the animation is a reference only; nothing plays it. One `open`
action can be unlocked by one kind of key. A container listener that locks the
container again on `unlocked` makes `open_container` fail after the key is used.

### Phase 13 review decisions

- Interaction handlers get no runtime guard against changing the container:
  `open_container` reads the lock again after them, and the header's contract
  stands. Behaviour that changes containers should follow their own listener.
- A listener that closes a container stops collection, including from `opened`.
- Interaction and receiver callbacks are copied before the call, so they may
  replace themselves.
- `TileData::interaction` is dispatched by `interact_with_tile` (14.5). Tiles are
  not entities, so `InteractionSystem` does not target them.


## Phase 14 — Reputation, quests, events and triggers

Phase 14 is a coordinated gameplay-systems layer. Keep the dependency direction
one-way: reputation and quest systems own their state and publish typed domain
notifications; the event interpreter and trigger system subscribe to those
notifications. Neither reputation nor quest progression calls into the event
interpreter. Interaction and container systems report what happened without
deciding what gameplay behaviour follows.

### Reputation (Phase 14.1)

`core::ReputationDefinition` is immutable project data. `engine::ReputationStore`
owns one playthrough's actor-target values and derives levels from definitions.
It publishes the typed `DomainNotification` variant to one engine-owned sink;
later systems add their types to the variant, and fan-out to several subscribers
belongs to the sink. Reputation knows nothing of quests or events.

### Quests (Phase 14.2)

`core::QuestDefinition` is immutable project data. `engine::QuestLog` owns
instances, progress, reward claims and runtime-created content, which never
enters the asset registry. It reads game state through `IQuestContext` and
`ReputationStore`, grants rewards through registered handlers, and publishes to
one `IDomainNotificationSink`. It does not subscribe to reputation changes: the
game (later the event layer) calls `refresh`. Attaching events and triggers to
runtime steps is left to the Phase 14.3 to 14.5 contracts.

### Event and trigger model (Phase 14.3)

The model lives in the shared core and depends on no engine system: it names
quests, reputation and items by ID. Trigger categories and their payload fields
are fixed there; the interpreter must fill those fields from domain
notifications.

### Domain notifications and event execution (Phase 14.3–14.5)

Use typed domain notifications as the boundary between gameplay state changes
and data-driven reactions. Notifications describe completed transitions rather
than asking subscribers to poll mutable systems. At minimum, the contract
covers interaction/container outcomes, reputation value/level/threshold
changes, quest availability and lifecycle changes, step/objective progress and
completion, event completion, and variable changes.

The event interpreter owns execution state and invokes registered action
handlers through owning systems' public APIs. Event data never executes
arbitrary C++ and the interpreter must not reach into unrelated system
internals. The data model supports typed payloads, source/actor filters,
composable conditions and validated action parameters. Trigger definitions
subscribe to notification categories and dispatch matching events through the
interpreter; runtime-created definitions have explicit ownership and persistence
rules.

Notification dispatch must be deterministic and safe against reentrancy. Queue
notification-driven event work rather than recursively running an unbounded
chain inside a state-change callback. Enforce limits for action count, nesting
depth and queued/chained executions, with cancellation and structured errors.
No-op updates and duplicate delivery must not duplicate quest progress, rewards
or one-shot trigger effects. Define which pending delayed executions and runtime
trigger/event states are persisted at save boundaries.

### Event interpreter (Phase 14.4)

`EventInterpreter` (engine) queues work in `start` and `publish` and runs it only
in `update`, in start order, each execution until it ends or reaches a delay.
Delays count from the update that reaches them; leftover time is not carried.

- Quest, reputation, variable, runtime definition, `event.start` and trigger
  actions are built in. `set_character_action_handlers` covers items, inventory
  limits, statistics and movement. The game registers the rest.
- A failed action ends its execution; earlier actions are not rolled back.
- A notification is turned into event requests by a router (the trigger system,
  14.5). Work caused by an execution is one level deeper; `EventLimits` bounds
  depth, queue sizes and actions per update.
- `reentry` applies per event, not per actor. Removing an event leaves running
  executions their copy.
- Runtime definitions are saved and restored; executions and pending
  notifications are not. `TriggerSystem` saves trigger state, including
  overrides of saved trigger assets (14.5).
- Publishers other than reputation and quests share `GameplayNotification`. The
  game publishes it; no system is wired to it yet.

### Gameplay integration (Phase 14.6)

Dependencies stay one-way: triggers use the interpreter, the interpreter uses
quests and reputation, and quests read reputation. The lower systems only know
the notification sink.

- Data advances quest objectives with a trigger whose event runs `quest.report`
  (or game code calls `QuestLog::report`).
- After each successful handler action the interpreter refreshes the actor's
  quests, so item and reputation objectives follow. Game code that changes that
  state itself still calls `QuestLog::refresh`.
- Save boundary: executions and waiting notifications are not saved. Save when
  `EventInterpreter::idle()` is true; saving otherwise discards that work, and a
  one-shot trigger that queued it stays spent.
- Restore by loading reputation, quests and trigger state into the systems.
  Loading publishes nothing.

### Character experience and level progression (Phase 14.7)

Progression is character-owned gameplay state. A character's experience, current
level and any progression-specific counters must remain attached to that
character when player control changes, when the character becomes AI-controlled,
or when multiplayer participants join or leave. A game may configure the
experience curve, level cap, award rules and level-up rewards; these are
project definitions, not constants embedded in the engine.

Experience awards enter through a stable progression API and may originate
from quests, combat, exploration, interactions, events or other systems. The
progression system validates and applies awards, resolves level thresholds in
a deterministic order, applies each level reward exactly once, and publishes
typed notifications for experience changes, level changes and reward grants.
`ProgressionStore` does not call the event interpreter; it publishes to the
notification sink. Quest rewards and event actions call it through registered
handlers.

### Skill trees, abilities, spells and effects (Phase 14.8)

Skill-tree, ability, spell and effect definitions are immutable project data.
Character runtime state separately records unlocked nodes, ranks, learned
abilities/spells and currently active effects. Unlocking a node validates its
prerequisites and costs, applies its defined unlocks once, and publishes a
typed notification. Tree definitions must be validated for missing references,
invalid costs and prerequisite cycles.

A spell is a reusable ability definition with explicit requirements, targeting,
costs and results. It may be learned permanently (for example, through a quest
reward or skill node) or granted for temporary use. Spell use must use the same
validated action/result boundary as other object-use and ability operations,
so spells can be used offensively, as weapon-like actions, or to affect world
objects without a separate hardcoded execution path for each spell.

An active effect is runtime state created from an effect definition. Effects
may be beneficial or harmful, immediate or periodic, timed or indefinite, and
may define stacking, refresh, dispel and expiration rules. Scheduled ticks and
expiration must be deterministic and have an explicit save/load policy. Effect
application, ticking, modification and removal publish typed notifications;
subscribers may request events/triggers through the notification boundary.
The effect system never calls the event interpreter directly. Learned permanent
abilities and active temporary effects are separate collections and lifecycles.

Use a shared effect/result contract where practical for spells, usable items,
weapons and object interactions. An operation reports a structured outcome and
may apply stat changes, damage, healing, status effects, inventory/world
changes, resource costs or typed notifications. Owning systems remain
responsible for validating and applying their own state changes.

Spells (14.8c): permanent access is the spell's ability in `SkillStore`;
`SpellStore` holds only temporary grants and cooldowns. A cast is validated in
full, then pays, then acts, and a rejected cast changes nothing. A failure while
acting is returned without a refund. The game measures distance, checks that a
target exists, answers conditions and handles object interactions.

Shared use (14.8d): spells and usable items return `UseResult` and validate
target, range, conditions, effects and object interactions through one internal
check. `ItemUser` uses held items and has no saved state. Events
(`spell.grant`), rewards (`spell_timed`, `spell_charges`) and items lend spells
through `SpellStore`. Spell currency costs come from a game-provided wallet.
Skill nodes reuse quest requirements (answered by `QuestLog`) and take item and
currency costs from a game-provided payer. Weapons do not use this contract.

### Crafting and object combination (Phase 14.9)

`RecipeDefinition` is immutable project data. `CraftingService` takes a request
naming the recipe, crafter, source inventories, output inventory and wallet.
`query` reports shortfalls and changes nothing. Both `query` and `craft` build
the resulting stacks and balances on copies and check every limit; `craft` then
commits all inventories and the wallet before any inventory listener or the sink
runs. The service is a friend of `Inventory` and `Wallet` for this.

Tools are searched in the sources in order. A damaged tool is the most worn
stack that can bear the loss, and stays at zero durability. Equipped items are
not searched. Conditions, requirements and abilities are answered by handlers
(`set_quest_requirements`, `set_skill_abilities`). `item_crafted` and
`crafting_failed` reach triggers; `report_crafting` reports a craft to quests.
There are no alternate or random outcomes and no crafting save state.

### Dependency and persistence rules

- Reputation, progression, skill trees, abilities, effects and crafting own
  their respective domain state and expose stable public APIs; none depends on
  the event interpreter.
- Quests may query reputation and progression through read-only requirement
  interfaces and apply rewards through registered reward handlers; they do not
  depend on events.
- Events depend on stable public interfaces for reputation, progression,
  skills/effects, quests, inventory, crafting, characters, world state and
  presentation/audio commands.
- Triggers consume typed notifications and dispatch event references; they do
  not own the state of the gameplay systems that publish those notifications.
- Save data stores mutable reputation, character progression, unlocked skills,
  learned abilities, active effect state, crafting-related inventory/wallet
  state and quest state, including runtime-created quest content, objective
  progress and reward-claim state. Runtime trigger state, scheduled effect
  ticks and pending delayed event executions follow explicit persistence
  policies. Immutable project definitions remain separate from save data.
- UI, dialogue, logging and future systems can independently subscribe to
  notifications; they need not route behaviour through events.

## Effects (Phase 14.8b)

- `EffectStore` is separate from `SkillStore`, so ending an effect cannot remove
  a learned ability.
- Statistic modifiers are queried, not written to the character, so nothing has
  to be reverted on removal or load.
- Time is integer milliseconds and advances from one due event to the next, so
  results do not depend on frame length.

## Cameras and split screen (Phase 15.3)

- `Camera` and `SplitScreen` use no SDL and only read the world, through a
  position function and `PlayerManager`.
- One world is drawn once per view: `PixelArtRenderer::set_view` offsets and
  clips the commands, so `Map::draw` takes `PlayerView::view` unchanged.

## Inventory screens (Phase 16.2)

- `InventoryUi` connects a `Ui` to a `Character`, an optional `ItemUser` and an
  optional `Container`. All changes go through their public operations.
- It keeps the IDs shown in each list and the chosen ID, never item data, so an
  item removed elsewhere is rejected rather than replaced by another row.
- Dropping removes units (no world pickup); quest items are refused. Only
  self-targeted uses work from the inventory.

## Player-facing UI (Phase 16.1)

- `Ui` holds screens, a screen stack, focus and list selection. It reads
  `InputState` actions and produces `UiQuad`s; only `draw_ui` uses the renderer,
  so layout and navigation need no display. It is separate from the editors.
- Game code acts on the returned `UiEvent`. Buttons can open a screen or go back
  from data alone.

## Audio foundation (Phase 18.1)

- `AudioSystem` owns an `AudioBackend` and an `AudioProcessor`. SDL types stay in
  `sdl_audio_backend.cpp`.
- The game thread only submits to a bounded single-producer queue. The audio
  thread drains it at the start of each block and owns all playback state.
- Shutdown closes the device first, so the callback has ended before the state is
  destroyed.

## Synthesizer (Phase 18.3)

- Instrument and sound-effect data and codecs are in shared core. `SynthVoice`
  in the engine generates notes on the audio thread, one per mixer voice, so no
  sample is rendered or stored.

## Music sequencer (Phase 18.4)

- `MusicData` (shared core) is the editable form. `AudioProcessor::load_song`
  expands it into an immutable `Song` that the audio thread reads.
- `render` splits each block at note starts, note ends, loop and song ends, so
  timing is exact to a frame. Time is counted in frames from an anchor that moves
  on a tempo change or loop.

## Music transitions and effects (Phase 18.5)

- The sequencer has two decks, so an outgoing song keeps its own time, loop and
  fade. A waiting switch is checked before the deck's loop or end, which makes
  boundary switches exact to a frame.
- `BusProcessor` holds one bus's effects. Its delay and reverb memory is
  allocated with the mixer (about 1.5 MB for four stereo buses at 48 kHz). A bus
  without effects is mixed straight to the output.

## Save games (Phase 18.7)

`save_game` is a layer over the existing serializers. Stores are replaced in
place; characters and containers are returned new. Everything is read and
checked first; triggers load last because their snapshot omits transient runtime
definitions, so it cannot serve as a rollback.

## Phase 19.1 — Editor application foundation

- `RetroForge::EditorFramework` (Core only, no SDL or ImGui) holds project
  loading, selection, undo/redo, logging and editor settings, so all of it is
  tested without a display. Assets are decoded by the shared codecs.
- A property edit patches the common metadata in the asset's JSON document and
  decodes the result with the kind's codec, so payloads are preserved.
- `retroforge_editor` (`editors/app`) is the SDL3 and Dear ImGui shell. Set
  `RETROFORGE_BUILD_EDITOR=OFF` to skip it and the Dear ImGui download.
