# Detailed Agent Guidance — Parallel Documentation

Use this document with [the workstream process](parallel-documentation-work.md) and [the task log](documentation-task-log.md). The process controls sequencing and isolation; this file supplies the evidence and writing standards.

## Read selectively

Always read:
1. `AGENTS.md`
2. `docs/ai/docs/parallel-documentation-work.md`
3. `docs/ai/docs/documentation-task-log.md`
4. The relevant entry in `documentation-opportunities.md`

Then read only the relevant sections of architecture, API contracts, data formats, testing guides, milestone prompts, source, headers, tests, and samples needed for the selected task. Read `docs/STATUS.md` only if needed to avoid conflict with active work; never edit it.

## Scope

- Documentation-only; all changes stay under `docs/ai/docs/`.
- Never modify status, progress, roadmap, README, active phase prompts, source, tests, build configuration, runtime assets, or project settings.
- Do not change phase numbers or completion claims.
- Do not create implementation folders or placeholders for future systems.
- Do not merge. Open a separate PR for owner review.
- If a useful change requires a protected file, record a recommendation instead.

## Evidence and writing

- Verify behavior against current source and public headers; use tests to confirm demonstrated behavior and constraints.
- Link repository paths, symbols, tests, and canonical docs.
- Avoid duplicating API and data-format specifications.
- Label maturity accurately: implemented, partial, planned, proposed, or unknown.
- Distinguish definitions/codecs from runtime consumers and editor support.
- Treat future folder designs as non-binding proposals.
- Record uncertainty; never invent APIs, formats, dependencies, or capabilities.

## Delivery

Complete one task per pass. Update the task log with the task's review state, branch, PR URL, files changed, checks performed, and next pending task. Validate links, paths, symbols, factual claims, and the isolation boundary. State what was and was not checked. Do not claim engine builds/tests were run unless they actually were.
