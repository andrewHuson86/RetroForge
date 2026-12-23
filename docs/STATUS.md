# Status

- **Current task:** Phase 4.3, input and frame timing (`docs/prompts/phase-4-3.md`)
- **Branch:** `phase-4-3-input-frame-timing`
- **State:** implemented; awaiting Windows build, tests and demo check
- **Last completed:** Phase 4.2 (`9a8f917`), 74/74 tests on Windows Debug and Release
- **Next:** Phase 4 review, then Phase 5.1 resource manager

## Known issues
- `PixelArtRenderer` still reports initialized if its `WindowSystem` is shut down
  first. Always shut down the renderer first. Fix during the Phase 4 review.
- No `LICENSE` file yet (owner's decision).
