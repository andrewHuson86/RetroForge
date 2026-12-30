# Parallel Documentation Work Process

## Purpose

This is a documentation-only workstream that runs independently of active engine development. It is not an engine milestone and must not change the active development sequence.

## Isolation rules

- Work on a dedicated branch created from the latest `main`; never commit directly to `main`.
- Keep all changes inside `docs/ai/docs/`.
- Do not edit `docs/STATUS.md`, `docs/PROGRESS_LOG.md`, `docs/DEVELOPMENT_ROADMAP.md`, `README.md`, or any active phase prompt.
- Do not change source, headers, tests, build files, runtime assets, project settings, phase numbering, or completion claims.
- Do not create implementation folders or placeholder source files for future systems.
- Do not merge. Open a separate pull request for owner review.
- If a useful change requires touching anything outside the permitted directory, record the recommendation here or in the relevant workstream document instead.

These restrictions override generic engineering instructions to update status or progress files.

## One-task-per-pass cycle

1. Read this process, `documentation-task-log.md`, and only the relevant section(s) of `documentation-opportunities.md`.
2. Check the previous workstream pull request recorded in the task log:
   - If it was merged, mark that task `merged` in the new branch's task log and continue.
   - If it is still open, do not start another task; report that owner review is pending.
   - If it was closed without merging, stop and ask the owner how to proceed.
3. Check out the latest `main` and create a fresh task branch. Do not build on a stale or previously reviewed branch.
4. Select the first eligible `pending` task in the task log. Complete only that task in this pass.
5. Inspect only the source, tests, samples, and canonical docs needed to verify that task. Source and public headers establish implementation; tests establish demonstrated behavior. Existing API/data docs are authoritative specifications where applicable.
6. Make focused documentation changes under `docs/ai/docs/`. Update the task log to `awaiting-review`, including the branch, PR URL, files changed, and next recommended task.
7. Check links, paths, symbols, factual claims, and the isolation boundary. Open a PR against `main` and provide a concise handoff.

Do not begin the next task in the same pass. The next pass starts only after the owner reviews and merges the current PR.

## Evidence and accuracy

- Verify behavior against current source and public headers; inspect tests where behavior or constraints need confirmation.
- Link to repository-relative files, symbols, tests, and canonical documentation.
- Prefer links over duplicating API contracts or data-format specifications.
- Label functionality accurately as implemented, partial, planned, proposed, or unknown.
- A roadmap item, prompt, file name, or data definition alone does not prove runtime support.
- Record uncertainty rather than guessing. Do not silently resolve conflicting phase/status information.

## Future-folder proposals

Future areas may be documented as proposals only. Explain proposed responsibility, dependencies, exclusions, reuse of existing contracts, and open decisions. Do not create the folders or imply the design is finalized.

## Final validation

Before opening the PR:
- Confirm every changed file is under `docs/ai/docs/`.
- Confirm protected files and engine files are unchanged.
- Check repository paths, Markdown links, and referenced symbols.
- Check that no planned capability is described as implemented.
- State exactly what was inspected and validated. Do not claim engine builds or tests were run unless they actually were.

## Relationship to engine development

The engine's active task remains authoritative. Merging this workstream does not advance an engine phase or update its status. If engine development later changes a documented contract, the normal engine task owns updates to canonical technical documentation.
