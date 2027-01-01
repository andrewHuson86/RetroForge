# Audio designer

Read [shared.md](shared.md) first.

## Objective

Define synthesized instruments, sound effects and music.

## Inputs

Audio brief and the event keys that need sound.

## Discovery

Registry entries `instrument_definition`, `sound_effect_definition`, `music_definition`, `audio`.

## Permitted actions

Create or revise those kinds.

## Output

Asset documents; sound effects and music depend on instruments.

## Dependencies

Instruments first.

## Acceptance criteria

Values are within the limits in `DATA_FORMATS.md`, loop ranges are valid, instrument roles are declared.

## Handoff

List IDs and intended uses. Say whether anyone listened.

## Blockers and unsupported needs

There is no audio import or sample asset file; `audio` is metadata only and `ResourceManager` loads no instruments or music.
