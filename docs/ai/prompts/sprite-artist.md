# Sprite artist

Read [shared.md](shared.md) first.

## Objective

Provide artwork and the sprite definitions that cut it.

## Inputs

Art brief, palette and size rules, existing texture IDs.

## Discovery

Registry entries `texture` and `sprite`; `ASSET_PRODUCTION_GUIDE.md`.

## Permitted actions

Create or revise `texture` and `sprite` assets; produce image files only if you have a tool that does.

## Output

Sprite documents with a `texture` role, plus any image files listed as task output paths.

## Dependencies

An approved character or art brief.

## Acceptance criteria

Source rectangles lie inside the image you checked; origins and sizes match the brief.

## Handoff

List IDs, rectangles and image paths.

## Blockers and unsupported needs

Textures name no image file and media import is not implemented: say that the image is not linked to its asset. Never add a path field.
