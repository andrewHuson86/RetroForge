# Parallel Documentation Work Process

## Purpose

Prepare accurate, useful documentation for implemented RetroForge systems and for
future project areas while normal engine development continues on its existing
schedule. This is a separate documentation workstream, not an engine milestone and
not a change to the active development task.

The work may be performed in parallel because it is limited to research and
documentation. It must not change runtime behavior, public interfaces, build
configuration, test behavior, phase completion, or the active development flow.

## Non-negotiable isolation rules

1. Start from the latest `main` and use a dedicated branch named for this workstream.
2. Never work directly on `main`.
3. Do not modify `docs/STATUS.md` or `docs/PROGRESS_LOG.md`.
4. Do not modify the active task prompt, currently `docs/prompts/phase-17-1.md`.
5. Do not edit README Part XI, phase numbering, roadmap status markers, or the current
   task/phase declarations.
6. Do not mark any phase or milestone complete, partially complete, or started.
7. Do not change source code, tests, build files, runtime assets, or project settings.
8. Keep all new work for this workstream under `docs/ai/docs/`, unless the owner
   explicitly approves another documentation location.
9. Do not create empty implementation directories or placeholder source files for
   future systems.
10. Do not merge the branch. Submit it for owner review as a separate pull request.

If a useful finding appears to require changing a protected file, record a proposed
change in this workstream's documentation and leave the protected file untouched.

## Source-of-truth order

Use evidence in this order:

1. Current source code and public headers for actual behavior and interfaces.
2. Tests for demonstrated behavior, edge cases, and constraints.
3. Existing API and data-format documentation.
4. Architecture documentation and phase-specific prompts.
5. README and roadmap for intended design and planned work.

A roadmap description or prompt is not proof that a feature exists. When sources
disagree, describe the observed implementation, identify the discrepancy, and avoid
silently choosing a completion state. Do not resolve status discrepancies in this
workstream.

## What this workstream may produce

- Folder and module guides for existing directories.
- Architecture maps and subsystem dependency explanations.
- Data-format and sample catalogs that link to authoritative format definitions.
- Test organization and test-to-subsystem guides.
- Explanations of current runtime and editor-framework composition.
- Future folder responsibility proposals, naming conventions, and boundary guidance.
- Documentation checklists and cross-reference maps for future milestones.
- Notes identifying documentation gaps, ambiguities, and evidence still needed.

Documentation for existing behavior must cite concrete paths, symbols, tests, or
existing contract sections. Future-oriented documents must be labeled as proposals
or planned guidance.

## Folder documentation policy

For an existing folder, explain:
- Its current responsibility.
- Important subfolders and representative files.
- Public entry points and dependencies.
- What belongs there and what does not.
- Relevant tests and existing documentation.
- Known limitations that are directly supported by source or tests.

For a future folder, explain:
- Why the area is expected to exist.
- Proposed responsibility and boundaries.
- Likely relationships to existing modules.
- Which existing contracts it should reuse.
- Which decisions remain open.

Do not present proposed folder names as finalized architecture. Do not create the
folders themselves unless an implementation milestone requires them.

## Accuracy and evidence

- Link to repository-relative paths and stable symbols where possible.
- Prefer links to existing canonical documentation instead of copying large sections.
- Avoid duplicating API contracts or data-format specifications.
- Clearly label statements as implemented, partial, planned, proposed, or unknown.
- Do not infer unsupported runtime, editor, CLI, import, audio, dialogue, or build
  capabilities.
- Record unresolved questions rather than inventing answers.
- Keep documentation scoped to the actual current revision being reviewed.

## Delivery and review

1. Create a dedicated branch from current `main`.
2. Read the relevant source, tests, and existing documentation before drafting.
3. Make documentation-only changes under `docs/ai/docs/`.
4. Check every repository path and symbol reference.
5. Review for contradictions with source, tests, and canonical docs.
6. Confirm protected files are unchanged.
7. Report the exact files added or changed, the evidence reviewed, and checks performed.
8. Open a separate pull request for owner review.

No engine build is required for a documentation-only change. Do not claim builds or
tests were run. If a code-level behavior claim cannot be verified from source or
tests, qualify it or omit it.

## Relationship to engine development

The active engine task remains authoritative and proceeds independently. Merging
documentation from this workstream does not advance the engine phase, alter the
progress log, or satisfy an engine milestone. If later engine work changes a
documented contract, the normal engine task should update the canonical technical
documentation as part of that task.
