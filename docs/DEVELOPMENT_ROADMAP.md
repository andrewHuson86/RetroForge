# Roadmap

Detailed design and original prompts are in `README.md`.

## Cross-cutting initiative — AI agent readiness

AI agent readiness is a project-wide requirement, not a numbered engine phase. The foundation is documented in `docs/ai/`. It must evolve alongside the engine so that a completed Forge can be used by specialized agents to plan, create, validate, revise and integrate game content. The initiative includes accurate capability discovery, versioned machine-readable asset schemas, task and project manifests, dependency-aware orchestration, deterministic validation reports, and end-to-end demonstration through agent-produced games. Documentation must distinguish implemented, partial and planned capabilities. Do not claim a workflow or tool is available until implemented and tested. Review this initiative when designing Phases 19–23, especially the project manager, builder, packaging and demonstration games.

| Phase | Deliverable | State |
|---|---|---|
| 0 | Project foundation | Done |
| 1 | Shared core and utilities | Done |
| 2 | Data models and serialization | Done |
| 3 | Validation framework | Done |
| 4.1 | Window system | Done |
| 4.2 | Pixel-art renderer | Done |
| 4.3 | Keyboard input and frame timing (added; pulled forward for Phase 8) | Done |
| 5.1 | Resource manager | Done |
| 5.2 | Sprite definitions and rendering | Done |
| 6 | Animation | Done |
| 7 | Entities and components | Done |
| 8 | Collision and movement | Done |
| 9 | Tiles and maps | Done |
| 10 | Map pieces and world transitions | Done |
| 11 | Items and inventory | Done |
| 12 | Equipment and characters | Done |
| 13 | Containers and interactions | Done |
| 14.1 | Reputation definitions, runtime values and notifications | Done |
| 14.2 | Quest definitions, progression and runtime-created quests/steps | Done |
| 14.3 | Event/trigger data model, conditions and validation | Done |
| 14.4 | Event interpreter and extensible action handlers | Done |
| 14.5 | Trigger matching, lifecycle and dispatch | Done |
| 14.6 | Reputation/quest/event integration and persistence | Done |
| 14.7 | Character experience and level progression | Done |
| 14.8 | Skill trees, abilities, spells and spell effects | Done |
| 14.9 | Crafting and object combination | |
| 15 | Controllers, rebinding and multiplayer | |
| 16 | UI and menus | Done |
| 17 | Dialogue and cutscenes | Done |
| 18 | Audio runtime, sequencing, gameplay integration, and saves | Done |
| 19 | Editor framework | |
| 20 | Editors, including keyboard music composition and sample conversion | |
| 21 | Game project manager | |
| 22 | Builder and packaging | |
| 23 | Demonstration games | |
| 24 | Release hardening | |



## Phase 14 — Reputation, quests, events, triggers and character progression

Phase 14 remains one top-level phase. Its milestones are ordered so reputation
and quest systems establish stable state and notification contracts before the
event interpreter and trigger system consume them. Character progression,
skills, spells and crafting build on those foundations and integrate through
the same character, inventory, event, trigger, reward and persistence contracts.

- **14.1 — Reputation:** reusable definitions, actor-to-target runtime values,
  configurable levels and thresholds, requirements, notifications and persistence.
- **14.2 — Quests:** immutable definitions and mutable instances, prerequisites,
  objectives/steps, lifecycle transitions, rewards, notifications and
  runtime-created quests/steps/objectives.
- **14.3 — Event and trigger data model:** typed event payloads, action and
  condition definitions, quest/reputation conditions, trigger definitions,
  runtime definitions, serialization and validation.
- **14.4 — Event interpreter:** ordered/conditional/delayed execution, registered
  action handlers, quest/reputation actions, runtime quest/step creation,
  runtime trigger creation, chaining limits and cancellation.
- **14.5 — Trigger system:** world, interaction, quest lifecycle,
  objective/step completion, reputation value/level/threshold and
  event/variable notifications. Includes runtime-created triggers and persistence.
- **14.6 — Integration:** end-to-end progression, runtime-created quest content,
  event/trigger chaining, save/restore, duplicate-delivery safety and cycle tests.
- **14.7 — Character experience and level progression:** configurable experience
  awards from gameplay events and actions; per-character experience and level
  state; configurable thresholds and advancement rules; level-up rewards such as
  statistic increases, skill points or abilities; notifications and typed events;
  and save/load persistence. Experience awards must be available to quests and
  to non-quest gameplay systems through a reusable progression interface.
- **14.8 — Skill trees, abilities and spell systems:** reusable skill, ability
  and spell definitions; configurable prerequisites, unlock requirements and
  costs; branching skill trees and character-specific learned skills; passive
  and activated abilities; and integration with level rewards, quest rewards
  and other gameplay events. Spell definitions support configurable targets,
  range, costs, requirements, duration and results. Effects may be beneficial
  or harmful, permanent or time-limited, and may modify statistics or
  capabilities. Temporary effects support expiration and configurable stacking,
  refreshing, replacement and removal rules. Periodic effects support behaviors
  such as damage over time, healing over time, regeneration and resource
  depletion. Effect application, periodic ticks, expiration and removal publish
  typed events and can activate the trigger system; event chaining must have
  safeguards against uncontrolled recursive execution. Spells may also function
  as attacks or weapons, or as usable objects/interactions with defined results.
  These use cases support configurable targeting, damage or other outcomes,
  charges, cooldowns, requirements and consumption behavior, with integration
  into combat, inventory, characters, events and triggers. Learned skills,
  unlocked abilities, permanent effects and active temporary effects are
  persisted with appropriate remaining-duration handling.
- **14.9 — Crafting and object combination:** data-driven recipes combine two
  input objects to produce a configured output object and quantity. A recipe may
  optionally require a tool or equipment and may define optional costs such as
  currency, resources or additional inventory items. Recipes define whether
  inputs, tools and costs are consumed, and the system validates requirements
  before crafting. The design may support configured failure or conditional
  outcomes. Crafting integrates with inventory, character, quests, events,
  triggers and notifications, with persistence for any crafting-related runtime
  state.

Reputation and quest systems publish typed domain notifications and do not
depend on the event interpreter. The interpreter and trigger system subscribe
through stable interfaces. Runtime-created quest content is owned by its quest
instance and never mutates shared asset definitions.

Progression and skill-tree definitions are reusable data, while each
character's experience, level, learned skills and active effects are mutable
runtime state. Learning a skill is distinct from applying a spell effect:
a character may permanently learn an ability while the effect of a particular
cast is temporary. Spell casting, spell effects and object-use results should
share reusable effect/result and event contracts where practical, rather than
requiring separate hardcoded implementations. Crafting recipes are likewise
data-driven and must not hardcode individual object combinations.

## Phase 18 — Audio runtime and saving

The audio work is divided into the following implementation milestones. The detailed requirements, interfaces, and acceptance checkpoints are maintained in the Phase 18 section of the project master specification in `README.md`.

- **18.1 — Audio backend and real-time foundation:** SDL3-backed device lifecycle, engine-owned interfaces, safe real-time processing, and command submission.
- **18.2 — Mixer, voices, and sample playback:** simultaneous playback, buses, voice priorities, and processed sample assets.
- **18.3 — Procedural synthesizer and instruments:** retro-inspired waveforms, envelopes, modulation, instrument presets, and generated sound effects.
- **18.4 — Music sequencer and transport:** tracks, patterns, notes, instruments, tempo, time signatures, and looping.
- **18.5 — Dynamic music, transitions, and processing:** tempo and playback controls, fades, crossfades, musical-boundary switching, and basic effects.
- **18.6 — Gameplay and event integration:** audio commands exposed to game systems and data-driven triggers.
- **18.7 — Save-game system:** persistent runtime game state, separate from reusable asset definitions.

## Phase 19 — Common editor framework and AI production foundation

Phase 19 establishes both the shared human-facing editor framework and the
programmatic contracts that future AI-assisted production tools will use. The
AI-related milestones are infrastructure and interface work, not a claim that
a fully autonomous multi-agent system already exists.

- **19.1 — Editor application foundation:** shared SDL3/Dear ImGui application,
  project loading, asset browsing, property inspection, previews, logging,
  selection, undo/redo and shared serialization.
- **19.2 — Machine-readable engine and asset capability registry:** versioned
  discovery of implemented asset kinds, schemas, dependencies, engine systems,
  operations, validation facilities and capability maturity.
- **19.3 — Structured asset operations interface:** documented programmatic
  create/read/update/validate/import/export/query operations using the same
  models and validation rules as the engine and editors.
- **19.4 — AI agent task and dependency framework:** versioned task contracts,
  inputs/outputs, acceptance criteria, dependencies, states, handoffs, history
  and asset traceability. This is a foundation, not a full autonomous
  orchestrator.
- **19.5 — AI agent prompts and role definitions:** reusable prompts for
  orchestration, planning, project analysis, specialist asset production,
  integration, validation and revision.
- **19.6 — AI validation and revision workflow:** structured findings,
  task-to-output traceability, bounded revisions and revalidation of changed
  outputs and affected dependencies.
- **19.7 — Shared editor widgets:** reusable selection, property, preview and
  validation widgets built on the shared data models and contracts.

These milestones must reflect the actual implementation. Planned or unavailable
operations must be reported as such, not advertised as implemented. The
capability registry, task schema, prompt library, editor interfaces and
validation behavior must remain synchronized as later phases add asset types
and project-level functionality.

## Phase 20 — Audio authoring tools

The editor phase includes an Audio and Music Editor and a Sample Editor. The required composition workflow is computer-keyboard note entry, live preview, recording, quantization, and sequence editing, with piano-roll and step-sequencer views. The sample workflow imports source audio and converts it into self-contained game samples through trimming, slicing, resampling, bit-depth reduction, loop editing, and related processing. External MIDI keyboard support and automatic full-song transcription are not initial requirements.
