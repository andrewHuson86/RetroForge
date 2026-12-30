# Parallel Documentation Workstream

This directory contains documentation-only work that can proceed alongside the active
RetroForge engine milestone without changing the engine's development status or task
sequence.

## Documents

- [Workstream process](parallel-documentation-work.md): scope, safeguards, branch rules,
  evidence requirements, and review process.
- [Documentation opportunities](documentation-opportunities.md): initial repository
  review and candidate documentation deliverables.
- [Agent task prompt](parallel-documentation-agent-prompt.md): a reusable, bounded
  prompt for carrying out this work.

## Isolation rules

This workstream is separate from the active engine task. It must not modify
`docs/STATUS.md`, `docs/PROGRESS_LOG.md`, the active task prompt, or roadmap completion
states. Work is delivered on a separate branch for independent review.

These documents are planning and documentation guidance. They do not change engine
architecture, declare planned functionality implemented, or authorize creation of
placeholder source directories.
