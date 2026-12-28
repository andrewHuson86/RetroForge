# Phase 14.7 — Character experience and level progression

Read README.md "Step 14.7" (the full requirements and checkpoint) and the
progression sections of `docs/ARCHITECTURE.md` and `docs/DATA_FORMATS.md`.
Inspect the character, statistics, quest reward, notification, event action and
trigger contracts.

## Scope

Implement data-driven experience and levels per character: definitions and
validation, a public award API, level-up rewards, typed notifications, event and
trigger integration, and save/restore without duplicate awards or rewards.
The progression system must not call the event interpreter. Skill trees and
abilities belong to 14.8.

## Completion

Test every checkpoint item headlessly, run available Debug and Release
builds/tests, update the docs and record exact checks and limitations.
