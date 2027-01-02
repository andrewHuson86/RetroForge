# Core API Contracts

## Result and errors

- `Error` carries an `ErrorCategory`, a stable machine-readable `code`, and a human-readable `message`.
- `Result<T>` represents either a value or an `Error`; callers should check it before accessing `value()` or `error()`.
- `Result<void>` represents success without a payload or a failure with an `Error`.
- Accessing the inactive result alternative throws `std::logic_error`. Normal control flow should use the boolean conversion or `has_value()`.

## Logging

- Engine and shared modules may accept an `ILogger&` from their owner.
- `ILogger::write` is the sink contract; concrete console, file, and editor sinks are outside this milestone.
- The message view is valid only for the duration of the call unless the sink copies it.

## Identifiers

- `AssetId` is a 128-bit UUID-shaped identifier, formatted as lowercase hexadecimal in the canonical 8-4-4-4-12 form.
- `AssetId::generate` produces a random version-4 UUID and reports entropy-source failures through `Result`.
- `AssetId::parse` validates the canonical layout and accepts upper- or lowercase hexadecimal digits.
- `EntityId` is a distinct 64-bit runtime identifier; zero is reserved as an invalid/default value.
- `VersionId` is a strongly named semantic version triple (major, minor, patch).
- Asset, entity, and version identifiers support equality, ordering, and standard-library hashing.

## Math and common enums

- `Vec2i` and `Vec2f` provide basic two-dimensional arithmetic.
- `RectI`, `RectF`, and `BoundingBox` use positive-area intersection semantics: touching edges do not intersect.
- Rectangles with negative width or height and bounding boxes whose minimum exceeds their maximum are invalid.
- `Color` stores 8-bit RGBA channels; alpha defaults to 255.
- `Axis`, `Direction2D`, and `AssetKind` are shared, non-owning classification enums.

## File and resource utilities

- `FileSystem::read_text_file` reads a file as bytes into a string; it does not perform text-encoding conversion.
- `write_text_file` truncates or creates the destination and reports failures through `Result`.
- `atomic_write_text_file` writes a sibling temporary file and replaces the destination atomically where the platform supports it (Windows uses replace-existing/write-through; POSIX uses rename).
- Directory creation is idempotent when the target is already a directory. Enumeration returns sorted paths and can be recursive.
- File extensions are returned in lowercase, including the leading dot.
- Relative-path resolution requires a non-empty relative path. Project resource resolution additionally canonicalizes the candidate and rejects paths outside the canonical project root, including escapes through existing symlinks.
- Resource paths are resolved, not required to exist; callers that need existence must check separately.

## Shared asset model

- `AssetMetadata` contains the stable `AssetId`, concrete `AssetKind`, schema `VersionId`, non-empty display name, optional description, and dependency references.
- Metadata validation rejects null IDs, unknown kinds, schema major version zero, blank display names or dependency roles, null/self dependencies, and duplicate dependency IDs.
- `AssetDefinition` is an immutable-facing polymorphic definition contract. It stores reusable metadata only; mutable per-game or per-playthrough state belongs to runtime instances and is not represented here.
- `IAssetDefinitionCodec` is the format-independent serialization boundary. Concrete codecs declare their supported asset kind and return failures through `Result`.
- `JsonAssetDefinitionCodec` reads and writes the common metadata envelope using the version-1 `retroforge.asset` JSON format. It rejects unsupported envelope versions and kind mismatches. It preserves the asset schema version without performing migrations.
- The current JSON codec serializes common metadata only; typed asset payloads are deferred until concrete asset-definition types exist.
- `AssetRegistry` owns shared immutable definitions keyed by `AssetId`. Registration rejects null, invalid, or duplicate definitions. Lookup reports invalid IDs and missing assets as structured errors.
- Registry enumeration is deterministic by ascending `AssetId`. The registry is not internally synchronized; its owning subsystem is responsible for thread confinement or external synchronization.


- `AssetDependencyResolver::resolve` analyzes every registered definition without modifying the registry. It returns a dependency-first load order when the graph is valid; ties are resolved by ascending `AssetId`.
- Missing references are returned with the source ID, missing target ID, and semantic role. Circular references are returned as deterministic closed paths (the first ID is repeated at the end). If either diagnostic collection is non-empty, the load-order vector is empty rather than exposing a misleading partial order.
- Resolution diagnostics are sorted deterministically. The resolver is single-threaded and expects the registry not to be mutated during the call.

## Validation framework (Phase 3.1)

- `ValidationSeverity` distinguishes informational messages, warnings, and errors.
- A `ValidationMessage` carries a stable caller-defined code, human-readable message, optional asset ID, object type, field path, and file path.
- `ValidationResult` preserves diagnostic insertion order, supports aggregation, and exposes severity counts. Warnings and informational messages do not prevent compilation; any error makes `can_compile()` false.
- `IObjectValidator` supplies rules for one `AssetDefinition`; future concrete asset validators can specialize these rules without changing the runner.
- `IProjectValidator` supplies project-wide rules and receives the read-only `AssetRegistry`.
- `ValidationRunner::validate_asset` runs all supplied object validators for one definition. `validate_project` runs object validators for every registered asset, then all project validators, and aggregates every diagnostic.
- The runner reports null assets and null validator entries as errors rather than silently skipping them. Validator implementations are responsible for assigning stable diagnostic codes and useful messages.
- `format_diagnostics` emits one line per message, including severity, code, available asset/file/field context, object type, and message. Output preserves aggregation order.


## Built-in validation rules (Phase 3.2)

- `AssetMetadataValidator` checks every common metadata invariant independently and emits a separate error for each issue, including invalid IDs/kinds/schema versions/names and malformed dependency entries.
- `AssetDependencyGraphValidator` reports missing dependency targets and directed dependency cycles using the shared resolver. Diagnostics include the referring asset where applicable and identify the `dependencies` field.
- Both validators implement the Phase 3.1 interfaces and can be passed directly to `ValidationRunner`. They are read-only and deterministic for a stable registry.
- The graph validator checks cross-asset reference integrity; it does not replace object-level metadata validation. Registering definitions still enforces the registry's existing metadata checks.


## Validation profiles (Phase 3.3)

- `ValidationProfile` configures diagnostics by exact, stable diagnostic code. Unconfigured codes remain enabled and retain the severity assigned by the validator.
- Each configured rule can be disabled or assigned a severity override (`info`, `warning`, or `error`). Overrides change the resulting diagnostic severity and therefore affect `ValidationResult::can_compile()`.
- Empty diagnostic codes are rejected with a structured `invalid_argument` result. Reconfiguring a code replaces its prior settings.
- `ValidationRunner` retains its original overloads, which use the strict build profile, and adds overloads accepting an explicit profile.
- The editor profile reports missing dependency targets and dependency cycles (and missing texture image files) as warnings so incomplete work remains visible without blocking an editor workflow. Runtime and build profiles retain validator-assigned severities; dependency graph errors therefore remain compilation-blocking.
- Profiles are applied after validators execute. They do not change validator behavior, mutate assets, or alter registry contents.


## Window and rendering system (Phase 4.1)

- \`WindowSystem\` owns SDL video-subsystem initialization, one SDL window, and
  its SDL renderer. It is non-copyable and shuts down automatically on
  destruction; callers may also call \`shutdown()\` explicitly.
- \`WindowConfig\` supplies a non-empty title, positive initial dimensions,
  resizability, and high-DPI window preference. Invalid configuration is
  rejected before SDL is initialized.
- Initialization and frame-rendering failures are returned through the shared
  \`Result<void>\` contract with SDL error details.
- \`poll_events()\` returns quit-requested and window-resized events for the
  owned window. A quit event also changes \`is_open()\` to false.
- \`render_frame(Color)\` clears and presents the window using the supplied
  RGBA clear color. It is a minimal renderer smoke path, not yet a sprite or
  logical-resolution renderer.
- SDL's video subsystem is process-global. The initial implementation assumes
  one owning \`WindowSystem\` instance at a time; multiple simultaneous window
  owners and subsystem coordination are not supported.


## Pixel-art renderer (Phase 4.2)

- `PixelArtRenderer::initialize` requires an initialized `WindowSystem` and a
  positive logical resolution. The renderer creates and owns a fixed-size RGBA
  render-target texture; SDL types remain hidden from the public API.
- A window has at most one `PixelArtRenderer`; a second `initialize` fails with
  `renderer.window_in_use`.
- Shutting down or destroying the `WindowSystem` first also shuts down its
  renderer, so either order is safe.
- Texture handles are not reused after `shutdown` and reinitialization of the
  same renderer.
- `begin_frame` selects and clears the logical target and starts a new command
  queue. Draw commands are accepted only between `begin_frame` and `present`.
- Rectangles and sprites are ordered by ascending integer layer. Commands
  submitted to the same layer preserve their submission order.
- `create_texture` accepts tightly packed RGBA8 data containing exactly
  `width * height * 4` bytes. Created textures use nearest-neighbor sampling
  and alpha blending. The renderer owns the texture until it is destroyed or
  the renderer shuts down.
- A sprite source rectangle of `{0, 0, 0, 0}` means the complete texture;
  otherwise it must be a positive rectangle within the texture bounds.
  Destination rectangles must have positive dimensions. Tint and alpha are
  applied per draw command.
- A texture cannot be destroyed while a queued sprite command in the current
  frame refers to it. Texture handles are local to their creating renderer.
- `present` draws queued commands into the logical target, restores the window
  target, clears letterbox space to opaque black, and scales the logical image
  using nearest-neighbor sampling. Integer scale is selected when enabled and
  it fits; smaller output sizes fall back to fractional scaling. The logical
  resolution never changes in response to window resizing.
- `calculate_presentation_rect` is a pure helper for testing the centered,
  aspect-preserving output rectangle. Rendering is camera-independent; camera
  transforms and entity integration are intentionally outside this milestone.


## Input and frame timing

- `set_fullscreen` requests borderless desktop fullscreen and fails before
  initialization. `is_fullscreen` follows requests and SDL fullscreen events.
- `poll_events` reports `key_pressed`, `key_released` (bound keys only, no
  repeats) and `focus_lost`. Call `release_all` on focus loss.
- `poll_events` opens and closes gamepads and reports their connection, buttons
  and axes. A window still initializes if SDL cannot start gamepad support.
- A control is bound to one action per `InputContext`. Changing bindings,
  profile or context releases held actions; a control that stays down counts
  again only after it is released.
- `InputSystem` ignores unassigned devices. A device has at most one player; a
  player can have several. A disconnection releases what the device held, and
  the next new gamepad goes to the first player that lost one.
- Players are input slots, not characters.
- `pressed` and `released` persist until `end_step`. Call it once after each
  simulation step, not once per rendered frame.
- `FixedStepClock::advance` returns 0 to `max_steps_per_frame` steps and drops
  whole steps beyond the cap.

## Resource manager (Phase 5.1)

- `ResourceManager` attaches to one initialized `PixelArtRenderer`, and a renderer
  accepts one manager. Either may be shut down or destroyed first.
- `load_texture(name, path)` loads a PNG and adds a reference. A loaded resource is
  not read again. One name maps to one file while loaded; otherwise the request
  fails with `resource.conflict`. Errors name the resource and path.
- A `ResourceId` stays bound to its name for the manager's lifetime. It is not an
  asset ID and must not be saved. The `TextureHandle` changes after a reload.
- `release` unloads at zero references. It fails while the texture is queued in the
  open frame. Manager shutdown drops queued sprites and unloads everything;
  renderer shutdown also unloads everything.
- Relative paths resolve against the working directory. Use
  `executable_directory()` for files shipped beside the program.

## Sprites (Phase 5.2)

- `SpriteDefinition` (shared core) is immutable project data. Exactly one
  dependency with role `texture` names its image by asset ID.
- An all-zero `source` is the whole image; zero `display_size` is the source size.
  `origin` is in display pixels from the top left; `offset` is in logical pixels.
- `make_sprite_command` places the origin at `position`, then adds the offset.
  Flipping mirrors image, origin and offset about `position`.
- The caller resolves the asset ID to a loaded `TextureResource`. A source that
  does not fit it fails with `sprite.source_out_of_bounds`.
- Draw the command with `PixelArtRenderer::draw_sprite`. Tint is left white.
- `SpriteDefinitionValidator` reports sprite problems as `asset.sprite.<error code>`.
  It ignores other assets and leaves metadata problems to `AssetMetadataValidator`.
- Serializing an asset with text that is not valid UTF-8 fails with `invalid_text`.

## Animation definitions (Phase 6.1)

- `AnimationDefinition` (shared core) is immutable project data. The animation's
  name is the metadata `display_name`.
- Frames refer to sprites by asset ID. Each referenced sprite is listed once with
  role `sprite`, and every such dependency is used by a frame.
- `AnimationDefinitionValidator` reports problems within one animation as
  `asset.animation.<error code>`.
- A sprite that does not exist is reported by `AssetDependencyGraphValidator`
  (`project.dependency.missing`). `AnimationReferenceValidator` reports one that
  is not a sprite (`project.animation.not_a_sprite`). Run both.

## Animation playback (Phase 6.2)

- `AnimationController` (engine) is advanced with the fixed simulation step.
  Time is kept in nanoseconds, so no remainder is lost between frames.
- `start`, `change`, `restart` and `update` return entered-frame events instead of
  calling callbacks. Completion is `AnimationUpdate::finished`, true once.
- `change` does nothing if the same definition object is selected and not stopped.
- Ping-pong does not repeat end frames. A one-shot returns to its starting frame.
- A one-shot finishes after its last frame's full duration.
  `return_to_first_frame` changes the frame shown without raising events.
- `sprite_id` is empty when stopped, or finished with `hide`.
- A moved-from controller is stopped with nothing selected.
- An update replays at most about `max_frames_per_update` frames of loops (always
  at least one loop). Surplus whole loops raise no events and are counted in
  `skipped_cycles`; the final position is still exact.

## Components (Phase 7.2)

- One component per type per entity (`component.duplicate`). The type is the
  exact class; lookup by a base class is not supported.
- `attach` takes effect at once. It fails for an unregistered type, an unknown
  entity, an entity being destroyed, or if `on_attach` removes the component or
  destroys the entity, including during an update.
- `ComponentManager::update` first calls `on_update_start` on every component,
  inactive entities included. `AnimationComponent::last_update` is cleared there.
- `remove` outside `ComponentManager::update` is immediate. During it, the
  component is not updated again but stays findable until the update ends.
- Entity destruction detaches components in reverse attachment order, then
  removes the entity. `ComponentManager` destruction detaches all of them.
- `on_attach` and `on_detach` must not throw.
- Use one `ComponentManager` per `EntityManager`, which must outlive it.

## Collision (Phase 8.1)

- `CollisionSystem` considers active, not dying entities with a transform and a
  collider. It reads them and moves nothing.
- World box = `bounds` + transform position. Touching is not overlapping. Empty,
  inverted or non-finite boxes never collide.
- A pair needs each mask to share a bit with the other's layer. It is `solid`
  only if both colliders are solid, otherwise `trigger`.
- `update` returns `began`, `stayed` and `ended` events ordered by ID pair, the
  lower ID first. A kind change gives `ended` then `began`.
- `query_box` and `query_point` filter by the collider's layer only.
- `sweep` returns hits along a straight displacement, by time in [0, 1) then ID.

## Character movement (Phase 8.2)

- `MovementSystem::step` moves active entities with a transform and a
  `MovementComponent`, in creation order. Call it once per fixed step, outside
  `ComponentManager::update`, then `CollisionSystem::update`.
- Controllers set `command.direction` (world space, +y down). It persists until
  replaced. Only its direction counts, not its length. It snaps to four or eight
  directions; a four-direction tie goes horizontal.
- A rate of 0 is instant. Deceleration applies when the target velocity is zero,
  acceleration otherwise, including reversals.
- Without the capability its mode needs, a mover is not steered.
- `MovementModifier` changes one step's parameters, in the order added. It must
  not add or remove entities or components.
- Each step sweeps x then y. Solids block and zero that axis of the velocity, so
  the other slides. Triggers, filtered pairs and solids already overlapped do not
  block. Without a usable collider a mover moves freely.
- Triggers crossed entirely within one step raise no event.

## Movement modes (Phase 8.3)

- Change modes with `request_mode`, slow or restrict with `apply_effect` and
  `remove_effect`, and grant abilities by setting `capabilities`. Events and
  equipment use these; writing `mode` directly skips validation.

| Mode | Capability | Speed | May be requested |
|---|---|---|---|
| walking, running | walk (+ run) | `speed`, `run_speed` | not from jumping; side view from falling only if grounded |
| jumping | jump | `air_speed` | from walking (grounded in side view), running (same), climbing |
| falling | none | `air_speed` | from any mode |
| swimming, climbing | swim, climb | `swim_speed`, `climb_speed` | inside a matching area, from any mode |

- An area is a trigger collider with a `MovementAreaComponent`, overlapping the
  mover, with layers and masks matching both ways. Entry is never automatic.
- At the start of a step, a mover that lost its mode's capability or area returns
  to walking. In side view, an unsupported walker or runner starts falling.
- Side view: y commands are ignored outside swimming and climbing. A jump starts
  at `jump_speed`, turns to falling at the apex or a ceiling, and lands as
  walking (request running again). With `gravity` 0 nothing falls. A mover with
  no collider has no ground.
- Top-down: a jump lasts `jump_duration` and ignores nothing: solids still block.
  Falling holds the mover until another mode is requested.
- Effects: scales multiply and blocked capabilities add up, in any order, after
  modifiers. A new effect replaces one with the same source. A timed effect
  counts down only while its mover is stepped.

## Equipment definitions (Phase 12.1)

Header `retroforge/core/equipment_definition.hpp`: `EquipmentLayout`,
`EquipmentDefinition`, their JSON codecs, `EquipmentValidator` and
`EquipmentReferenceValidator`. `validate()` checks one asset; the reference
validator checks kinds, categories, slots and one definition per item. It leaves
missing assets to `AssetDependencyGraphValidator` and only warns about an item
with a category but no definition.

## Equipment runtime (Phase 12.2)

Header `retroforge/engine/equipment.hpp`: `Equipment`. `equip` needs an empty
slot, `swap` an occupied one, and `unequip` returns the item to an inventory. A
failed call changes nothing and reports no event. Listeners run after both sides
have changed; a swap reports the unequip first. `set_restrictions` forbids slots
or categories. `set_durability` records wear and reports no event.

## Characters (Phase 12.3)

Headers `retroforge/core/character_definition.hpp` and
`retroforge/engine/character.hpp`. `Character::create` and `restore` return a
new character. `equip`, `swap` and `unequip` act on its own inventory.
`control_character` fails unless the character is available and its control
state matches the controller's source.

`Equipment::load` takes the wearer's inventory, raises no events and changes
nothing on failure.


## Reputation (Phase 14.1)

`core::ReputationDefinition` describes one faction, organization or individual
target; the asset ID is the target ID. `find_reputation_definition`,
`ReputationDefinitionValidator` and `JsonReputationDefinitionCodec` follow the
other definition types.

`engine::ReputationStore(registry)` holds values keyed by actor ID (any non-null
`AssetId`) and target ID. `value`, `level` and `meets` are read-only. `set`,
`increase`, `decrease` (non-negative amounts) and `reset` clamp to the bounds and
change nothing on failure. A `ReputationRequirement` combines an inclusive
minimum, maximum and exact level ID; at least one is required. It tests current
state; "has reached a threshold" is a minimum.

`set_sink` takes a non-owning `IDomainNotificationSink`. After each change it
receives `ReputationValueChanged`, then `ReputationLevelChanged` if the level
differs, then one `ReputationThresholdCrossed` per threshold in the direction of
travel. No-ops and `load` publish nothing. A change made inside `publish` applies
at once and its notifications are queued; the sink must end such chains, must
not throw and must not destroy the store.

`serialize` and `load` save the values; `load` replaces them all or none.

## Quests (Phase 14.2)

`core::QuestDefinition` is immutable; `engine::QuestLog` owns every
`QuestInstance` of one playthrough. The game supplies an `IQuestContext` (item
counts, statistics, world flags; `CharacterQuestContext` is provided) and the
`ReputationStore`.

- `offer` / `create_runtime` make an `available` instance; `activate` rechecks
  requirements. `complete` needs `active`; `fail` and `abandon` accept
  `available` or `active`. Ended instances never change status. One open
  instance per owner and definition; completed quests are offered again only if
  `repeatable`.
- `progress` and `report` advance signal objectives of the current step.
  `item_collection`, `quest_state` and `reputation` objectives are checked from
  state; call `refresh` after that state changes.
- A `QuestSignal` with a `delivery_id` counts once per instance. Without one,
  each report counts.
- Rewards are granted on completion, at most once per instance. A failed reward
  stays unclaimed until `claim_rewards` succeeds. Handlers must be all or
  nothing and must not throw. `set_standard_reward_handlers` registers item,
  currency, statistic and reputation handlers.
- `add_step` and `add_objective` change only the instance.
- Notifications: `QuestAvailable`, `QuestActivated`, `QuestProgressed`,
  `QuestObjectiveCompleted`, `QuestStepCompleted`, `QuestCompleted`,
  `QuestFailed`, `QuestAbandoned`, each with a `QuestRef` (IDs and status before
  and after).
- `load` is refused from a sink or reward handler.

## Event and trigger definitions (Phase 14.3)

`core/event_definition.hpp` holds data only: `EventData`, `TriggerData`,
`Condition`, the asset definitions with their codecs, and `RuntimeDefinitions`
for content owned by a playthrough (never registered as assets).

- `validate_event_data` and `validate_trigger_data` check structure and types.
  `check_event_references`, `check_trigger_references` and
  `validate_runtime_definitions` also check references; run them on validated data.
- Action IDs and parameter types come from an `ActionSchemas` value.
  `standard_action_schemas()` gives the built-ins; a game adds its own entries
  and passes them to the validators and codec.
- `EventDefinitionValidator` and `EventReferenceValidator` plug into the
  validation framework.
- Not checked: asset references inside nested quest content, step and objective
  IDs named by conditions, and payload fields of triggers created by
  `trigger.create`.

## Trigger system (Phase 14.5)

`engine/trigger_system.hpp`. `TriggerSystem` is the interpreter's router.

- Publish `GameplayNotification` to the interpreter for areas, interactions,
  containers, items, entities, locations, timers, dialogue, game start, map load
  and variables. `fields` uses the names of `payload_field`; a malformed
  notification is refused. Reputation and quest categories only come from their
  typed notifications. The interpreter publishes `event_completed` itself.
- Filters and conditions are tested in `update`. Asset triggers fire in ID order,
  then runtime triggers in creation order.
- A one-shot trigger is spent when its event is queued. If the queue refuses or
  skips it, it is not spent. A later cancel or failure does not restore it.
- `add`, `remove`, `remove_owned` and `set_enabled` manage triggers.
  `trigger.create` takes optional `owner` and `step`. Runtime triggers owned by a
  quest or step are removed after its ending notification is matched.
- `serialize` holds spent and enabled state of `saved` triggers and persistent
  runtime definitions. `load` replaces them and cancels all executions.
- `interact_with_tile` turns a tile interaction into `object_interacted`
  (`key` the action, `source_id` the tile definition).

## Gameplay integration (Phase 14.6)

- `quest.report` calls `QuestLog::report` for the actor. `type` is
  `entity_defeat`, `interaction`, `dialogue`, `location` or `container`;
  `target`, `key`, `count` (positive) and `delivery` are optional. Without
  `delivery`, every run counts.
- Every successful handler action is followed by `QuestLog::refresh` for its
  actor.
- `EventInterpreter::idle` is true when no execution or notification waits. It is
  the save boundary that loses no event work.

## Domain notifications, events and triggers (Phase 14.3–14.6)

The notification contract is typed and engine-owned. Publishers report completed
state transitions; subscribers receive immutable data containing stable source,
actor and domain-object IDs plus relevant before/after values or status.
Dispatch order is deterministic. Notification-driven event work is queued to
prevent reentrant recursive execution.

The event data model supports ordered action definitions, typed parameters,
event payloads, references and composable AND/OR/NOT conditions. Conditions
include reputation value/level, quest status, step/objective state, inventory,
statistics, variables and world state. Trigger definitions identify notification
categories, optional source/actor filters, conditions, one-shot/repeatable
policy and persistence.

The interpreter provides an extensible registry of action handlers; event data
never executes C++. It supports sequential, conditional and delayed execution,
variables, chaining, cancellation, structured errors and completion
notifications. Registered actions cover reputation changes, quest lifecycle/
progress/rewards, runtime quest/step/objective creation and runtime
trigger/event creation alongside existing engine actions. Enforce limits on
action count, nested/chained depth and queued executions with deterministic
ordering and explicit cycle/reentrancy protection.

Gameplay systems do not depend on the interpreter. Handlers call each system
through its public API. Trigger dispatch is driven by typed notifications and
does not mutate reputation or quest state. Runtime-created event/trigger content
has explicit owner and save/restore semantics.

## Character progression (Phase 14.7)

`core::ProgressionDefinition` is immutable; `engine::ProgressionStore` owns the
state of one playthrough, keyed by character instance ID.

- `add` enrols a character. `award` and `award_rule` are the only ways to gain
  experience; amounts must be positive. A delivery ID counts once per character.
- Reaching levels grants their rewards once, in level then definition order. A
  failed reward does not undo the award; `claim_rewards` retries it.
- Handlers return the value before and after, must be all or nothing and must
  not throw. `set_standard_level_reward_handlers` registers item, currency,
  statistic and reputation handlers. `skill_points` is built in.
- Notifications, after the change and its rewards: `ExperienceGained`,
  `LevelChanged` (one per award), `ProgressionRewardGranted`. Trigger
  categories: `experience_gained`, `level_changed`,
  `progression_reward_granted`.
- `set_experience_reward_handler` adds the quest reward type `experience`.
  `set_progression_action_handlers` handles `experience.award`, which takes
  exactly one of `amount` or `rule`.
- `load` publishes and grants nothing, and fails while a reward is being granted.

## Abilities and skill trees (Phase 14.8a)

`core::AbilityDefinition` and `core::SkillTreeDefinition` are immutable;
`engine::SkillStore` owns what each character has learned.

- `learn_node` learns one rank and spends its cost with
  `ProgressionStore::spend_skill_points`. `can_learn_node` checks without change.
- Node `conditions` are answered by the condition handler; without one they fail.
- `grant_ability` learns an ability directly. All learning is permanent.
- Notifications: `SkillNodeLearned`, `AbilityLearned` (first time only). Trigger
  categories: `skill_node_learned`, `ability_learned`.
- `set_ability_reward_handler` adds the level and quest reward type `ability`,
  with the ability as `target`. `set_skill_action_handlers` handles
  `ability.grant`.
- An ability granted by a level reward is published before that award's
  progression notifications.
- Save the skill document with the progression document, or points and ranks
  disagree.

## Effects (Phase 14.8b)

`engine::EffectStore` owns the active effects of targets, by instance ID. It does
not touch learned abilities or call the event interpreter.

- A target has one instance of an effect. `stacking` decides what applying it
  again does. A non-empty `group` replaces other effects of that group.
- `remove` and `remove_all` end any effect; `dispel` only dispellable ones.
- Actions are carried out by handlers registered per type;
  `set_health_effect_handler` adds `health`. A failing handler is reported, and
  the effect and time still advance.
- `apply` actions run for a new instance or an added stack; `tick` and `expire`
  actions on those events; `remove` actions when ended early. Amounts are per
  stack. `modifiers` sums statistic modifiers; the game adds them to statistics.
- `update` runs in time order, then by target ID and application order; a tick
  precedes an expiry. At most 60 000 ms per call.
- State changes before deliveries. A chain of applications from deliveries stops
  at 8 (`effects.recursion`). `update`, `serialize` and `load` fail meanwhile.
- Notifications and trigger categories: applied, changed, ticked, expired and
  removed (`reason`: `removed`, `dispelled`, `replaced`).

## Shared use and costs (Phase 14.8d)

- `SpellStore::cast` and `ItemUser::use` return `UseResult`. A rejected use
  changes nothing; a failure while acting is returned without a refund. Error
  codes start with `spells.` or `items.`.
- `ItemUser` needs its own condition and object handlers. It publishes
  `item_used` (`item_id`, `quantity`) after success.
- A grant replaces the grant of that spell from the same source. Items use their
  definition ID as the source; rewards use the spell ID.
- `SpellStore::set_wallet_handler` supplies the wallet for currency costs.
- `set_quest_requirements` answers node requirements from a `QuestLog`;
  `SkillStore::set_payer_handler` supplies who pays item and currency costs.
  Without them such nodes cannot be learned.
- `set_spell_reward_handlers` and `set_spell_action_handlers` add the rewards
  and `spell.grant`.

## Cameras and split screen (Phase 15.3)

- One camera per human player. Two areas apply in player ID order; a single
  player has the whole screen. `set_direction` and `set_layout` replace each
  other. Views are not scaled: a smaller area shows less of the world.
- `horizontal` stacks the views; `vertical`, the default, puts them side by side.
- A character switch transitions the camera; a new camera snaps.
- Draw coordinates after `set_view` are relative to the area. `reset_view`
  returns to the whole screen for shared drawing. Layers span all views.

## Audio (Phase 18.1)

- Call `AudioSystem` from one thread. `submit` never waits; a full queue returns
  `audio.queue_full` and drops nothing already queued. Commands take effect at
  the next audio block.
- Zero rate or channels in `AudioConfig` means the device's value. Accepted: 0 or
  8000-192000 Hz; 0, 1 or 2 channels; queue capacity 1-4096.
- `AudioSource::render` runs on the audio thread: no blocking, allocation,
  logging or file I/O. After `AudioBackend::close` returns it is not called.
- Device loss is not reported yet.

## Synthesizer (Phase 18.3)

- `AudioProcessor::play_note` copies the instrument and note into the queue and
  uses a normal voice: buses, volume, pan, priority, pause, restart and stop
  apply. The note ends after its gate and release; `loop` is rejected.
- `stop` cuts the note without its release.
- `SynthVoice` never allocates. The same instrument, note and rate give the same
  samples within one build; matching across compilers is not promised.

## Music sequencer (Phase 18.4)

- `load_song` copies the music and one instrument per track; `music_instruments`
  resolves them from a registry. Songs are freed like samples.
- `play_music` always starts from the beginning at the song's tempo, replacing
  any music, including the same song.
- Pause, resume, stop and tempo calls are ignored when there is nothing to act
  on. Stop cuts music voices; a song that ends or loops lets them release.
- A tempo change keeps pitch and position. Note ends follow the new tempo;
  envelope and vibrato times do not change.
- Notes use shared mixer voices on the music bus. The default music priority is
  1, above the default for other sounds. `stop_all` also stops the transport.
- State and position are as of the last rendered block.

## Music transitions and bus effects (Phase 18.5)

- `switch_music` starts another song from its beginning: at once, at the next bar
  line or at the loop end. Both fall back to the song end. `play_music` is an
  immediate cut. One request can wait; a newer one replaces it.
- A waiting request is dropped by `cancel_music_transition`, `fade_out_music`,
  `stop_music`, `stop_all` or unloading its song.
- Crossfades are linear. Only two songs sound at once: another switch cuts the
  oldest. A crossfade from paused music is a cut. With nothing playing, the new
  song fades in.
- Tempo, rate, pitch and loop-region calls act on the incoming song and are
  ignored while music is stopped (volume fades too). A new song starts with its
  own tempo and loop, rate 1 and pitch 0.
- `set_music_loop` ignores a region that ends beyond the playing song.
- `set_bus_effects` replaces every effect of one bus. Changes are not ramped.
  Turning an effect off drops its tail. Bus volume applies before effects; mute
  and master volume after them.

## Gameplay audio (Phase 18.6)

`engine/game_audio.hpp`. `GameAudio` runs audio commands by asset ID, and
`set_audio_action_handlers` connects the `audio.*` event actions to it.

- `play_sound` starts a new voice on every call; the voice limit and priority
  rules apply.
- `play_music` does not restart the current song: a waiting switch is dropped and
  a paused song resumes, keeping its volume, tempo and loop. A stopped, ended or
  fading-out song starts again. Asking again for the waiting song replaces the
  request. Pass `keep_current = false` (action parameter `restart`) to restart.
  `AudioProcessor::switch_music` and `play_music` still restart by default.
- Errors: `audio.reference.missing`, `audio.reference.kind`, or the validation
  error of an invalid definition. Literal event references of a wrong kind fail
  earlier, with `invalid_reference`.
- With a null mixer (no device), references are checked and commands succeed
  without effect; values are not checked.
- Songs load on first use and stay loaded. Use a new `GameAudio` after
  `AudioSystem::shutdown`.
- Tempo and loop act on the playing song, not a waiting one, and are ignored
  while music is stopped.

## Save games (Phase 18.7, `save_game.hpp`)

- `save_game` / `write_save` fail with `save.busy` unless
  `EventInterpreter::idle()`; `load_game` / `read_save` also refuse during an
  update.
- A failed load leaves the stores unchanged. `save.rollback_failed` means they
  could not be put back and the game must be discarded.
- The loading game must register its actions, open the same world definition and
  supply the same optional stores and wallet owners (`save.mismatch`).
- Loading returns new characters and containers. The game replaces the old ones
  before its next update, reattaches listeners and world object components, and
  applies positions, variables, settings and `PlayerManager::restore`.
- Other errors: `save.corrupted`, `save.unsupported_version`,
  `save.no_migration`, `save.invalid_contents`, and the error of the store or
  asset that refused its part.

## Agent tasks (Phase 19.4, `editors/framework`, `agent_tasks.hpp`)

Contract, states and codes: `docs/ai/TASK_FORMAT.md`.

## Validation workflow (Phase 19.6, `editors/framework`, `validation_workflow.hpp`)

Contract, report format and codes: `docs/ai/VALIDATION.md`.

## Editor widgets (Phase 19.7, `editors/framework`, `widgets.hpp`)

`asset_kinds` lists the kinds a project holds. `duplicate_groups` runs both
functions under "Duplicate assets" over the project, including unsaved edits;
`duplicate_choices` returns a whole group if any member passes the kind and text
filters, otherwise nothing.
`dependent_list` returns the assets that declare a direct dependency on one, in
path order, including unsaved edits. IDs used only inside a document, without a
declared dependency, are not listed.

Display-free widget logic: asset choices by kind, reference resolution, issue
text, project folder check and sprite layout. `read_value`, `with_value` and
`Session::set_value` read and replace an existing document value by JSON pointer
(numbers, enumerations, colors, references). The shared codec checks the result;
a rejected value changes nothing. Dependencies are not updated automatically.
`preview_image_path` returns the image file of a texture, or of a sprite's
texture, without decoding it. Errors: `texture_not_found`, `image_not_set`,
`image_outside_project`, `image_not_found`, `image_unreadable`, or the sprite's
or texture's own validation error. `image_region` returns the texture coordinates
and display size of a sprite, or nothing if its source rectangle does not fit.
The editor app decodes the PNG and draws it; that is not covered by CTest.
Drawing is in `editors/app/src/widgets.hpp`. Animation preview uses the engine's
`AnimationController`.

## Sprite editing (Phase 20.2a, `editors/framework`, `sprite_editing.hpp`)

Library functions for the sprite editor; no screen uses them yet.

- `grid_region` returns the whole grid cells spanning two image pixels, or
  nothing for a margin, spacing, partial cell or invalid grid.
- `PixelView` maps between screen and image pixels at an integer zoom.
- `texture_size` reads a texture's size from its PNG header; it is empty when
  the texture names no image.
- `create_sprite` and `update_sprite` write through `AssetOperations` and fail
  with `sprite_source_outside_image` when the source leaves the image.
  `update_sprite` replaces only the document's `sprite` object. Cropping is the
  source rectangle; image files are not changed.

## Asset operations (Phase 19.3, `editors/framework`, `asset_operations.hpp`)

`retroforge::editor::AssetOperations` is the library interface for asset work
without the editor UI. There is no command-line tool.

| Operation | Input | Output |
|---|---|---|
| `open`, `reload` | project directory | snapshot, or the project loading error |
| `read` | asset ID | `AssetInfo`: metadata, path, document text, direct dependents |
| `query` | optional kind, text, direct dependency | matching `AssetInfo`, in path order |
| `required_assets` | asset ID | transitive dependency IDs in load order |
| `validate` | optional profile (default editor) | load problems and validator findings |
| `validate_asset` | asset ID | findings about that asset, editor profile |
| `check` | document text | `WriteReport`; writes nothing |
| `create` | relative path, document text | `WriteReport`; writes a new file |
| `update` | asset ID, document text | `WriteReport`; replaces that file |
| `remove` | asset ID | `WriteReport`; deletes that file |

- `Session::import_media` and `Session::remove_asset` run these for the open
  project and reload it. They are refused while there are unsaved changes and
  clear the undo history. `remove_asset` also refuses a document that changed on
  disk since the project read it.
- `validate`, `validate_asset`, `check`, `create`, `update` and
  `Project::issues` also check that each texture's image file is a PNG inside
  the project (see DATA_FORMATS.md).
- `import_media(source, relative_path)` copies a PNG to a new `.png` path in the
  project and writes `<name>.texture.json` beside it, returning a `WriteReport`.
  It overwrites nothing. Errors include `media_not_found`, `media_not_png`,
  `media_path_exists`, `media_copy_failed` and `asset_path_exists`. A failed
  import leaves no files, though it may leave new folders.
- `remove(id)` deletes the asset's document only; an image it names stays. It
  fails with `asset_in_use`, listing the dependents' paths, while another asset
  depends on it. It also refuses a change that adds validation errors or a file
  changed since it was read (`file_changed_on_disk`), and reports `remove_failed`
  if the file cannot be deleted. Files that did not load are not checked.
- `asset_operations()` lists every operation. `export_media` is unsupported and
  fails with `unsupported_operation`.
- `WriteReport` holds `status` (`Result<void>`), `diagnostics` and, once the
  document decodes, `id`. Nothing is written unless `status` succeeds.
- Writes are judged with the editor profile: a change is refused
  (`validation_failed`) only if it adds an error, in this asset or another.
  Errors already there do not block it. Missing dependencies and cycles are
  warnings, but validators of typed references report some missing targets as
  errors, so create referenced assets first.
- Validation uses the shared codecs, every engine object and project validator
  and `AssetDependencyResolver`. Diagnostics carry the asset ID and relative
  path where known.
- The document is written as given. To keep unknown members, change the text
  that `read` returned. `update` cannot change the ID or kind and touches no
  other file.
- `create` needs a new relative `.json` path inside the project, not the project
  file's name and not in a linked directory. Missing directories are made.
- Stable error codes: `asset_not_found`, `duplicate_asset_id`,
  `asset_path_exists`, `invalid_asset_path`, `invalid_resource_path`,
  `resource_path_escape`, `asset_identity_changed`, `file_changed_on_disk`,
  `validation_failed`, `unresolved_dependencies`, `unsupported_operation`,
  `unreadable_asset` and `filesystem_error`. Codec and project loading errors
  keep their own codes.
- It is a snapshot without locking. `update` refuses a file changed since it was
  read; other outside changes are seen after `reload`.

## Duplicate assets (Phase 20.1, `editors/framework`, `asset_duplicates.hpp`)

Both functions take a span of `AssetInfo`, such as the result of
`AssetOperations::query`, and return groups of two or more asset IDs. Each group
keeps the input order; groups are ordered by their first asset. They change
nothing and read no files.

- `find_duplicate_names` groups assets with the same kind and display name,
  case-insensitive for ASCII only. Empty names are ignored.
- `find_duplicate_content` groups assets whose documents hold the same JSON,
  ignoring `asset.id`, `asset.display_name` and `asset.description`. Member order
  and formatting do not matter; array order and unknown members do. Documents
  without an `asset` object are ignored. Image files are not compared: textures
  naming different `texture.file` paths are not grouped, even if the images match.
