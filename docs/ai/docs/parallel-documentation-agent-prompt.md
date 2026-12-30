# Agent Prompt — Parallel RetroForge Documentation Work

## Assignment

Work in the RetroForge repository on a documentation-only side workstream. The
purpose is to improve navigation and explain implemented modules, contracts,
tests, samples, and proposed future folder boundaries while the engine's active
development task proceeds independently.

Start by reading:

1. `AGENTS.md`
2. `docs/ai/docs/parallel-documentation-work.md`
3. `docs/ai/docs/documentation-opportunities.md`
4. `docs/ai/README.md`
5. The relevant sections of `docs/ARCHITECTURE.md`,
   `docs/API_CONTRACTS.md`, `docs/DATA_FORMATS.md`, `docs/TESTING_GUIDE.md`,
   and `docs/MANUALTESTS.md`.
6. Relevant source headers, implementation files, tests, sample assets, and
   milestone prompts for the specific documentation topic.

Read `docs/STATUS.md` only to understand the repository's current context and
avoid conflicting with active development. Do not edit it.

## Absolute scope restrictions

This assignment is documentation-only.

- Create and edit files only under `docs/ai/docs/`.
- Do not modify `docs/STATUS.md`, `docs/PROGRESS_LOG.md`,
  `docs/prompts/phase-17-1.md`, `README.md`, or
  `docs/DEVELOPMENT_ROADMAP.md`.
- Do not change phase numbering, task state, milestone completion, or the active
  development sequence.
- Do not edit source code, headers, tests, build files, CMake configuration,
  runtime assets, or project settings.
- Do not create empty source folders, placeholder implementation files, or
  scaffolding for future engine systems.
- Do not merge to `main`. Deliver a separate branch and pull request for owner
  review.
- If an improvement requires changing a protected file or canonical contract,
  document the recommendation in this workstream and leave that file unchanged.

These restrictions override generic instructions that normally require updating
the engineering status and progress log for an implementation task.

## First task: verify and refine the documentation audit

Review the current repository tree and the existing technical documentation.
Verify each candidate in `documentation-opportunities.md`. Inspect actual source
and test files before making claims about behavior or dependencies.

Correct the audit if necessary. Do not infer completion from the existence of
source files, tests, or documentation. The roadmap and status may contain
unresolved or inconsistent state; report this as an observation and do not
change it.

## Follow-on documentation deliverables

Work in small, independently reviewable increments. Prioritize the following:

1. **Shared core guide** — explain the current `shared/core` responsibilities,
   public contracts, serialization/validation layers, and relevant tests.
2. **Engine core subsystem map** — map implemented runtime subsystems to public
   headers, implementation files, dependencies, tests, and canonical docs.
3. **Unit test index** — group tests by subsystem and describe test execution
   expectations only when verified from test code and CMake configuration.
4. **Sample asset catalog** — list sample files, asset kinds, dependencies, and
   what each demonstrates; validate examples against current format contracts.
5. **Runtime launcher guide** — explain the actual launcher composition and demo
   asset flow.
6. **Editor framework guide** — document the actual current framework foundation
   and clearly separate it from planned editor application functionality.
7. **Future-area proposals** — describe proposed documentation and folder
   responsibilities for dialogue/cutscenes, audio, editors, project management,
   builder/packaging, and demonstration games. Mark all proposals as planned or
   proposed, not implemented.

Keep each guide focused. Prefer linking to canonical technical documentation
rather than copying detailed API or schema definitions. Add diagrams only when
they materially clarify real dependencies and can be kept accurate.

## Required documentation conventions

For every factual behavior claim:
- Cite repository-relative file paths and relevant symbols, tests, or existing
  contract sections.
- Use precise maturity labels: implemented, partial, planned, proposed, unknown.
- Distinguish a definition/codec existing from a runtime consumer or editor
  supporting it.
- Distinguish current demo behavior from future project/game tooling.
- State limitations when supported by code, tests, or current documentation.
- Do not invent file formats, APIs, commands, folder names, or capabilities.
- Record unresolved questions instead of guessing.

For future folder proposals:
- Explain responsibility, expected contents, dependencies, and exclusions.
- Identify which existing shared contracts should be reused.
- Label the proposal as non-binding until the relevant engine milestone designs
  and implements it.
- Do not create the proposed folder in the source tree.

## Validation and review

Before delivery:
1. Check every Markdown link and repository path.
2. Check code symbols against current source.
3. Check sample references and asset kinds against current data-format contracts.
4. Check that no claim describes planned work as implemented.
5. Check that all changes are confined to `docs/ai/docs/`.
6. Check that `docs/STATUS.md`, `docs/PROGRESS_LOG.md`,
   `docs/prompts/phase-17-1.md`, `README.md`, and
   `docs/DEVELOPMENT_ROADMAP.md` are unchanged.
7. Do not run or report engine builds/tests unless they are genuinely necessary;
   this is a documentation-only task. If sample parsing or link checks are run,
   state the exact checks and results.

Deliver:
- The branch name and pull-request URL.
- A list of documentation files added or changed.
- A short summary of source, test, and documentation evidence reviewed.
- Exact validation performed and anything not checked.
- Any unresolved architectural questions that require owner input.

Do not update the engineering progress log or status as part of this assignment.
