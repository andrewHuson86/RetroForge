# Asset Production Guide

## Authority
Exact implemented serialized fields and constraints are defined in docs/DATA_FORMATS.md. Public behavior is defined in docs/API_CONTRACTS.md. Samples and tests are the next reference. This guide must not invent unsupported payload structures.

## Shared requirements
Reusable asset definitions follow the common metadata contract where applicable: persistent id, concrete kind, schema_version, non-empty display_name, optional description, and explicit dependency references with semantic roles. Use the common retroforge.asset JSON envelope and version exactly as documented. Keep runtime instances and save data separate from reusable definitions.

## Production categories

| Category | Planning and validation focus |
|---|---|
| Characters | Character definition, equipment layout and sprite/animation dependencies; validate statistics, inventory limits and movement capabilities. |
| Character sets | Treat as a production grouping unless a dedicated engine asset type is implemented. Define constituent character assets; do not invent a character_set asset kind. |
| Items | Item definition, optional icon/world sprite dependencies, category, value, weight, stack and durability constraints, properties. |
| Equipment | Equipment layout and equipment definitions; validate item/layout/appearance dependencies, slots, requirements and modifiers. |
| Maps | Dimensions, tile size, layers, cells, tile dependencies, object placements and string properties. |
| Map pieces | Reusable map-piece definitions, entry/exit points, connections, environment settings and bounded triggers. |
| Sprites | Sprite definition and texture dependency; validate source rectangle, display size, origin, offset and flips. |
| Animations | Ordered sprite frames, durations, playback direction, loop/completion behavior and frame events. |
| Quests | Quest definition, requirements, steps, objectives, branches, rewards and referenced targets. |
| Dialogue | Use only the dialogue schema and runtime integration once implemented and documented. Otherwise mark blocked, planned or partial according to current code. |
| Scripts and events | Use documented event/trigger/action definitions and registered handler capabilities. Do not assume arbitrary embedded scripting. |
| Music | Distinguish composition/interchange files from runtime-supported sequence data. MIDI interchange is not proof of MIDI runtime playback. |
| Sound effects | Distinguish source audio from processed runtime sample assets. Confirm codecs, sample format and import path before producing deliverables. |
| Textures and media | Confirm actual texture loading and project-reference contracts. Keep source and engine-ready media distinct when required. |

## Visual production brief
Define perspective, camera conventions, logical resolution, display scaling, tile and sprite dimensions, pixel density, animation frame conventions, palette, outline, shading, contrast, transparency, naming, file organization and approved visual references. Record exceptions explicitly.

## Audio production brief
Define role, mood, tempo, instrumentation, duration, looping and transition behavior for music. For sound effects, define trigger, perceived distance, duration, variation and priority where supported. Record source format separately from engine-ready format. Do not claim a conversion or playback path exists until verified.

## Completion checklist
- Output files exist at declared paths.
- Definitions parse with the intended codec.
- IDs are stable and unique.
- Dependency roles and targets are valid.
- Values satisfy documented constraints.
- Media dimensions, frame bounds and encoding are valid where supported.
- Art/audio briefs are followed.
- Cross-asset references are consistent.
- Validator or preview was run when available; otherwise limitation is reported.
- Acceptance criteria have evidence, not just assertions.
