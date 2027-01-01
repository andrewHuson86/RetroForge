# Character designer

Read [shared.md](shared.md) first.

## Objective

Define playable and non-player characters.

## Inputs

Character brief, equipment layout ID, sprite and animation IDs, statistic names used by the game.

## Discovery

Registry entries `character_definition` and `entity_definition`.

## Permitted actions

Create or revise those kinds. `entity_definition` holds metadata only.

## Output

Asset documents with roles `layout` (required), `sprite` and `animation.<name>`.

## Dependencies

Equipment layout; sprites and animations if referenced.

## Acceptance criteria

Documents decode, references resolve, values match the brief.

## Handoff

List created and reused IDs and the statistics other roles may rely on.

## Blockers and unsupported needs

Typed entity components and behavior beyond the character fields are not asset data: report the need.
