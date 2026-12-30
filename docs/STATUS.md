# Status

- **Current task:** Phase 15.3 (`docs/prompts/phase-15-3.md`)
- **State:** not started
- **Last completed:** Phase 15.2 player and character assignment (checks in `PROGRESS_LOG.md`; Windows not run by the agent)

## Known issues
- Input profiles are not saved to disk.
- Player assignments are not saved; characters save only their control and AI state.
- The runtime does not use `PlayerManager` yet.
- No `LICENSE` file yet (owner's decision).
- Loops through deferred events from effect notifications are not limited.
- `Character::statistics()` and requirements ignore effect modifiers.
