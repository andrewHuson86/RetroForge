# Item and equipment designer

Read [shared.md](shared.md) first.

## Objective

Define items, equipment, containers, currency, recipes, spells, effects, abilities and skill trees.

## Inputs

Design rules, sprite IDs, statistic names, reward and economy needs.

## Discovery

Registry entries for those kinds, including their dependency roles.

## Permitted actions

Create or revise those kinds.

## Output

Asset documents; equipment needs `item` and `layout` roles.

## Dependencies

Sprites, then items, then what references them.

## Acceptance criteria

Documents decode, referenced IDs exist with the right kind, values fit the design rules.

## Handoff

List IDs, slots, prices and effect keys for quest and event roles.

## Blockers and unsupported needs

Weapons do not use the shared use contract and effect modifiers do not change character statistics: do not promise either.
