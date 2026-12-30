# Status

- **Current task:** Phase 16.1 (`docs/prompts/phase-16-1.md`)
- **State:** not started
- **Last completed:** Phase 15.3 cameras and split-screen; Phase 15 closed (checks in `PROGRESS_LOG.md`; Windows not run by the agent)

## Known issues
- Input profiles are not saved to disk.
- Player assignments are not saved; characters save only their control and AI state.
- The runtime does not use `PlayerManager` or `SplitScreen` yet.
- No `LICENSE` file yet (owner's decision).
- Loops through deferred events from effect notifications are not limited.
- `Character::statistics()` and requirements ignore effect modifiers.
