# Status

- **Current task:** Phase 16 review (`docs/prompts/phase-16-review.md`)
- **State:** not started
- **Last completed:** Phase 16.3 standard menus (checks in `PROGRESS_LOG.md`; Windows not run by the agent)

## Known issues
- Input profiles are not saved to disk.
- Player assignments are not saved; characters save only their control and AI state.
- The runtime does not use `PlayerManager` or `SplitScreen` yet.
- Dropped items are removed; nothing appears in the world.
- Menu sounds are names only; demo saves and settings are not written to disk.
- The inventory screens only fit the 320x180 canvas at UI scale 1.
- No `LICENSE` file yet (owner's decision).
- Loops through deferred events from effect notifications are not limited.
- `Character::statistics()` and requirements ignore effect modifiers.
- UI text is a 3x5 font: capitals, digits and some punctuation; long text is cut off.
- The test binary run directly (not through CTest) fails one `SDL_SetHint` check in `test_map.cpp`.
