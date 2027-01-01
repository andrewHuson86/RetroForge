# Phase 19.2: capability registry

Build Step 19.2 in README.md "Phase 19" (machine-readable engine and asset
capability registry). See also `docs/ai/` and `docs/DEVELOPMENT_ROADMAP.md`.

## Scope

- A versioned, machine-readable registry of what this revision implements: asset
  kinds, formats, fields, dependency roles, validators and diagnostics, with
  maturity (implemented, partial, experimental, planned).
- Source code, codecs and tests are the authority. Do not list roadmap items as
  implemented.
- Discoverable without launching a game.
- Include the project file and the editor's limits.

## Checkpoint

Tests detect malformed or contradictory entries, and the documentation explains
how tools and agents find and read the registry.
