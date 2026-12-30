# Agent Guide

## Mission
Create or modify game-project content that conforms to the exact capabilities and formats implemented by the checked-out RetroForge revision. Do not invent fields, asset kinds, APIs, commands, editor features, or runtime support.

## Required discovery sequence
1. Read AGENTS.md and docs/STATUS.md.
2. For engine work, read the active task file. For game-content work, read the game brief and project manifest.
3. Read relevant sections of docs/DATA_FORMATS.md and docs/API_CONTRACTS.md.
4. Check docs/DEVELOPMENT_ROADMAP.md for capability maturity.
5. Inspect representative samples and tests.
6. Confirm available tools and permissions; do not assume a CLI, editor, renderer, audio backend, or import path exists.

## Capability states
- Implemented: code and documented contract exist in this revision.
- Partial: some pieces exist, but integration or workflow is incomplete; name what is missing.
- Planned: in roadmap/design but not implemented.
- Experimental: available but not a stable project contract.

A documented JSON structure does not imply that every runtime consumer, editor, importer, or build pipeline supports it.

## Asset creation rules
- Assign persistent unique asset IDs using the established ID contract.
- Use only asset kinds and payload fields supported by the current codec.
- Declare dependencies with exact semantic roles.
- Keep reusable definitions separate from mutable runtime/save state.
- Preserve existing IDs when revising assets unless a new asset is required.
- Do not silently change shared assets to satisfy one consumer.
- Use relative project paths and follow path-containment rules.
- Keep binary media in files and reference it only through a supported project mechanism.
- If a required format or capability is not implemented, report the blocker rather than fabricating a compatible-looking file.

## Work and handoff
Before editing, identify inputs, outputs, dependencies, and acceptance criteria. After editing:
1. Parse and validate produced files with available supported tools.
2. Check references, dependency roles, and required media files.
3. Run relevant tests or previews when available; report exact commands and results.
4. List warnings, unresolved dependencies, assumptions, and unrun checks.
5. Return changed paths, created/reused asset IDs, and validation evidence.
6. Do not mark a task complete merely because files were written.

If a validator or preview facility is unavailable, say so and perform only checks that can actually be performed.
