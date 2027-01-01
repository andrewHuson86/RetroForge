# Changelog

## 0.1.0 — Foundation in progress
- Established the initial C++20 CMake project structure and target boundaries.
- Added a minimal runtime executable and foundation tests.


## 0.1.0 — Phase 4.1 window and rendering foundation
- Integrated SDL3 as the engine's windowing and 2D rendering dependency.
- Added RAII-managed window/renderer lifecycle, resize and quit events, and a
  minimal clear/present operation.
- Updated the runtime launcher to exercise the SDL window loop.


## 0.1.0 — Phase 4.2 pixel-art renderer
- Added a fixed logical-resolution render target and nearest-neighbor presentation.
- Added centered letterboxing and integer scaling with fractional fallback for
  outputs smaller than the logical canvas.
- Added queued rectangle and texture-backed sprite commands with layer ordering,
  source/destination rectangles, RGBA tint, and transparency.
- Replaced the solid-color runtime smoke test with a layered pixel-art scene
  containing a generated transparent test sprite.


## 0.1.0 — Phase 4.3 input and frame timing
- Added keyboard actions, focus handling and a fixed 60 Hz step clock.
- The demo sprite can be moved with WASD or arrows; Escape exits.


## 0.1.0 — Phase 4 review
- Window shutdown now shuts down its renderer first; one renderer per window.
- Texture handles are no longer reused after renderer reinitialization.
- Added fullscreen toggling (F11 in the demo).


## 0.1.0 — Phase 5.1 resource manager
- Added cached, reference-counted PNG texture loading.
- The demo sprite is now loaded from a PNG. SDL 3.4 or later is required.

## 0.1.0 — Phase 5.2 sprites
- Added sprite definitions with JSON save and load, and sprite-sheet drawing with
  origin, offset, scaling and flipping.

## 0.1.0 — Phase 5 review
- Added sprite validation to the validation framework.
- Serializing text that is not valid UTF-8 now returns an error instead of throwing.


## 0.1.0 — Phase 6.1 animation definitions
- Added animation definitions with per-frame timing and events, a JSON codec and
  validators.

## 0.1.0 — Phase 6.2 animation playback
- Added the animation controller with exact timing, looping, completion and frame
  events. The demo shows one animated sprite.

## 0.1.0 — Phase 6 review
- Fixed a crash when using a moved-from animation controller.


## 0.1.0 — Phase 7.1 entity management
- Added runtime entities with stable IDs, active state, metadata, deterministic
  updates and safe destruction.

## 0.1.0 — Phase 7.2 components
- Added the component framework: type registration, attachment, removal, lookup,
  lifecycle, updates and the initial component types.

## 0.1.0 — Phase 7 review
- An inactive entity's animation component no longer keeps reporting old events.
- `attach` during an update now fails if `on_attach` removes the component or
  destroys the entity.

## 0.1.0 — Phase 8.1 collision
- Added box collision with layers, masks, solid and trigger events, box and point
  queries, and swept queries.

## 0.1.0 — Phase 8.2 character movement
- Added four and eight direction movement with acceleration, sliding collision,
  capability flags and modifiers. The demo player is blocked by walls and a block.


## 0.1.0 — Phase 8.3 advanced movement
- Added walking, running, jumping, falling, swimming and climbing modes, top-down
  and side-view rules, movement areas and timed movement effects.

## 0.1.0 — Phase 9.1 tile definitions
- Added tile asset definitions (kind `tile`), JSON codec, validators, engine
  mappings and sample tile assets.

## 0.1.0 — Phase 9.2 map data and rendering
- Added map definitions, a JSON codec, validators and a sample map.
- Added runtime map loading, collision layers, tile effects and culled drawing.
- Added `ColliderComponent::fixed` and `MovementSystem::perspective`.

## 0.1.0 — Phase 10.2 world maps
- Added world assembly, validation and section transitions with per-instance
  object state.
- `Map::load` accepts a world origin.

## 0.1.0 — Phase 11.1 items
- Added item definitions (codec, validators, lookup) and item instances.

## 0.1.0 — Phase 11.2 inventory
- Added inventories with capacity limits, stack operations, atomic transfers,
  change notifications and JSON serialization.

## 0.1.0 — Phase 11.3 currency
- Added currency definitions with denominations, wallets with limits and
  transfers, conversion, and item-backed coin exchange.

## 0.1.0 — Phase 11 review
- `Inventory::exchange` now rejects exchanging an item for itself.


## 0.1.0 — Phase 12.1 equipment definitions
- Added data-driven equipment definitions and layouts with codecs, validators and
  samples.

## 0.1.0 — Phase 12.2 equipment runtime
- Added equipping, unequipping and swapping with requirements, restrictions,
  derived statistics, weight, durability and events.

## 0.1.0 — Phase 13.1 interaction framework
- Added `InteractionSystem`: range, direction, availability, prompts,
  requirements, multiple interactions per target and events.

## 0.1.0 — Phase 13.2 chests and containers
- Added container definitions and runtime containers: two-way transfer,
  collection, locks and keys, saved state and opening through interactions.

## 0.1.0 — Phase 13 review
- Closing a container from a listener now stops collection.
- Interaction and receiver callbacks may safely replace themselves.


## 0.1.0 — Phase 14.1 reputation
- Added reputation definitions, per-actor runtime values, requirements, typed
  change notifications and save/restore.

## 0.1.0 — Phase 14.3 event and trigger data model
- Added event and trigger definitions, composable conditions, typed actions,
  runtime-owned definitions, versioned codecs and validation. No execution yet.

## 0.1.0 — Phase 14.4 event interpreter
- Added event execution with delays, conditions, variables, chaining,
  cancellation, limits, completion reports and a registry of action handlers.
- `trigger.create` gained an optional `event` parameter.

## 0.1.0 — Phase 14.7 character progression
- Added data-driven experience, levels and once-only level rewards per character,
  with notifications, triggers, quest and event integration, and save/restore.

## 0.1.0 — Phase 14.8a abilities and skill trees
- Added ability and skill tree definitions and per-character learning, with skill
  point costs, notifications, triggers, an event action, rewards and save/restore.

## 0.1.0 — Phase 14.8b timed and periodic effects
- Added reusable effect definitions and a runtime effect store with stacking,
  dispelling, expiry, notifications and save/restore.

## 0.1.0 — Phase 14.8c spells
- Added spell definitions and a runtime spell store with permanent and temporary
  access, targeting, range, conditions, health and item costs, charges,
  cooldowns, character effects, world-object interactions and save/restore.

## 0.1.0 — Phase 14.8d shared use
- Added item use with a result and checks shared with spells, temporary spell
  access from items, rewards and `spell.grant`, spell currency costs, and skill
  node requirements and item and currency costs. Phase 14.8 is closed.

## 0.1.0 — Phase 14.9 crafting
- Added recipe definitions and atomic crafting with tools, costs, requirements,
  capacity limits and notifications. Phase 14 is closed.

## 0.1.0 — Phase 15.1 input abstraction
- Added gamepad support, input contexts, reassignable player profiles and device
  routing.

## 0.1.0 — Phase 15.3 cameras and split-screen
- Added cameras with following, bounds and transitions, two-player split
  layouts, and clipped renderer views. Phase 15 is closed.

## 0.1.0 — Phase 16 review
- Menu and inventory status messages are cleared when their screens are left.
  Phase 16 is closed.

## 0.1.0 — Phase 18.1 audio backend
- Added the engine audio interfaces, an SDL3 backend and a bounded command queue.
  T toggles a test tone in the demo.

## 0.1.0 — Phase 18.2 mixer, voices and samples
- Added in-memory sample playback with four buses, volume, pan, mute, master
  volume, looping, pause/resume/restart, voice priority and a voice limit.
- The runtime plays a demo beep on Y and toggles a looping hum on U.

## 0.1.0 — Phase 18.3 synthesizer and instruments
- Added synthesized notes (pulse, triangle, sawtooth, sine, noise, ADSR,
  tuning, vibrato, pitch slide) and saved instrument and sound-effect
  definitions. I and O preview them in the runtime.

## 0.1.0 — Phase 18.4 music sequencer
- Added saved music (tracks, patterns, arrangement, loop region) and a
  frame-accurate sequencer with play, pause, resume, stop and tempo changes.

## 0.1.0 — Phase 18.5 dynamic music and effects
- Added music switching (immediate, bar, loop end) with crossfades, fades,
  cancellation, rate, pitch and loop-region changes, voice rate, and per-bus
  distortion, bit/rate crush, filters, delay and reverb. New demo keys: N, B, H,
  G, V, C.

## 0.1.0 — Phase 18.6 gameplay audio
- Added `GameAudio` and handlers for the `audio.*` event actions, with new actions
  for pause, resume, fades, tempo, loop, buses and effects. Repeating the current
  song no longer restarts it through this API.
- `audio.play_sound` and `audio.play_music` now reference sound effect and music
  definitions instead of `audio` assets.
- Fixed triggers never firing on `sequence_completed`.

## 0.1.0 — Phase 19.1 editor foundation
- Added `retroforge_editor`: dockable panels, project loading, asset browser,
  name and description editing with undo/redo, sprite layout preview and errors.
- Added the project file `retroforge.project.json`.

## 0.1.0 — Phase 19.3 asset operations
- Added the `AssetOperations` library API: create, read, update, validate and
  query assets; delete and media import/export report `unsupported_operation`.

## 0.1.0 — Phase 19.4 agent task framework
- Added task document validation, dependency ordering, state transitions and
  downstream impact detection (`TaskGraph`); extended the task schema.

## 0.1.0 — Phase 19.6 validation and revision workflow
- Added task output validation with a machine-readable report, revision
  requests, gated completion and revalidation of affected tasks.

## 0.1.0 — Phase 19 review
- Fixed the editor's Errors panel skipping most engine validators.
