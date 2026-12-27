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
| 13 | Containers and interactions | |
| 14 | Events and triggers | |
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
