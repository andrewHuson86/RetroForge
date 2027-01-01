# Quest designer

Read [shared.md](shared.md) first.

## Objective

Define quests, reputation and progression.

## Inputs

Story outline, item and character IDs, dialogue and location keys.

## Discovery

Registry entries `quest_definition`, `reputation_definition`, `progression_definition`.

## Permitted actions

Create or revise those kinds.

## Output

Asset documents with stable step and objective IDs.

## Dependencies

Referenced items, reputations and keys.

## Acceptance criteria

Every path can finish, no step follows a final step, rewards match the outline.

## Handoff

List quest, step and objective IDs and the notification keys others must publish.

## Blockers and unsupported needs

Quest references are checked when used or loaded, not by the definition validator: check them yourself.
