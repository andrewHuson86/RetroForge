# Roadmap

Detailed design and original prompts are in `README.md`.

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
| 14.2 | Quest definitions, progression and runtime-created quests/steps | |
| 14.3 | Event/trigger data model, conditions and validation | |
| 14.4 | Event interpreter and extensible action handlers | |
| 14.5 | Trigger matching, lifecycle and dispatch | |
| 14.6 | Reputation/quest/event integration and persistence | |
| 15 | Controllers, rebinding and multiplayer | |
| 16 | UI and menus | |
| 17 | Dialogue and cutscenes | |
| 18 | Audio runtime, sequencing, gameplay integration, and saves | |
| 19 | Editor framework | |
| 20 | Editors, including keyboard music composition and sample conversion | |
| 21 | Game project manager | |
| 22 | Builder and packaging | |
| 23 | Demonstration games | |
| 24 | Release hardening | |



## Phase 14 — Reputation, quests, events and triggers

Phase 14 remains one top-level phase. Its milestones are ordered so reputation
and quest systems establish stable state and notification contracts before the
event interpreter and trigger system consume them.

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

Reputation and quest systems publish typed domain notifications and do not
depend on the event interpreter. The interpreter and trigger system subscribe
through stable interfaces. Runtime-created quest content is owned by its quest
instance and never mutates shared asset definitions.

## Phase 18 — Audio runtime and saving

The audio work is divided into the following implementation milestones. The detailed requirements, interfaces, and acceptance checkpoints are maintained in the Phase 18 section of the project master specification in `README.md`.

- **18.1 — Audio backend and real-time foundation:** SDL3-backed device lifecycle, engine-owned interfaces, safe real-time processing, and command submission.
- **18.2 — Mixer, voices, and sample playback:** simultaneous playback, buses, voice priorities, and processed sample assets.
- **18.3 — Procedural synthesizer and instruments:** retro-inspired waveforms, envelopes, modulation, instrument presets, and generated sound effects.
- **18.4 — Music sequencer and transport:** tracks, patterns, notes, instruments, tempo, time signatures, and looping.
- **18.5 — Dynamic music, transitions, and processing:** tempo and playback controls, fades, crossfades, musical-boundary switching, and basic effects.
- **18.6 — Gameplay and event integration:** audio commands exposed to game systems and data-driven triggers.
- **18.7 — Save-game system:** persistent runtime game state, separate from reusable asset definitions.

## Phase 20 — Audio authoring tools

The editor phase includes an Audio and Music Editor and a Sample Editor. The required composition workflow is computer-keyboard note entry, live preview, recording, quantization, and sequence editing, with piano-roll and step-sequencer views. The sample workflow imports source audio and converts it into self-contained game samples through trimming, slicing, resampling, bit-depth reduction, loop editing, and related processing. External MIDI keyboard support and automatic full-song transcription are not initial requirements.
