# Status

- **Current task:** Phase 19.1 editor application foundation (`docs/prompts/phase-19-1-editor-foundation.md`)
- **State:** not started
- **Last completed:** Phase 18 review (by reading code; nothing built or run)
- **Cross-cutting initiative:** AI agent readiness foundation documented in `docs/ai/`; follow-on capability schemas and tooling remain planned.

## Known issues
- Input profiles are not saved to disk.
- The runtime does not save or load games.
- Saves omit game-created entities, inventories outside characters and containers, and world object components other than position.
- Saves are not forced to disk (no fsync), keep no backup, and have no lock against two writers.
- The runtime does not draw dialogue yet; conversations are never saved.
- The runtime does not draw or play sequences; their audio references are not played.
- The runtime does not run events, so it does not use `GameAudio`.
- The runtime does not use `PlayerManager` or `SplitScreen` yet.
- Dropped items are removed; nothing appears in the world.
- Menu sounds are names only; demo saves and settings are not written to disk.
- The demo layouts only fit the 320x180 canvas at UI scale 1 (by design for inventory).
- Samples exist only in memory: no sample asset file format or loader yet (not in `ResourceManager`).
- Mixer gain, pan, stop and pause changes are not ramped, so they can click.
- Loops cover the whole sample; no loop points or playback-position query yet.
- Audio device loss is not reported.
- Synth waveforms are not band-limited, so high notes alias.
- Notes have a fixed length (no live note-off); stopping one can click.
- Instruments and sound effects are not loaded by `ResourceManager`.
- No music position seek. A third song cuts the oldest during a crossfade, which can click.
- Effect changes are not ramped; effects apply to whole buses, not single voices.
- Songs take instruments directly or from a registry; `ResourceManager` does not load music.
- Effects with a higher priority than the music can take its voices.
- `GameAudio` and the audio actions cannot set music rate or pitch or master volume, or cancel a waiting switch (README 8.1).
- `load_game` reads the whole file before applying the 64 MiB limit.
- A save variable tagged `integer` above the signed 64-bit maximum wraps instead of being rejected (hand-edited files only).
- No `LICENSE` file yet (owner's decision).
- Loops through deferred events from effect notifications are not limited.
- `Character::statistics()` and requirements ignore effect modifiers.
- UI text is a 3x5 font: capitals, digits and some punctuation; long text is cut off.
- The test binary run directly (not through CTest) fails one `SDL_SetHint` check in `test_map.cpp`.
