# Rules for AI development sessions

RetroForge is a modular C++20 2D game development system (SDL3, CMake, Catch2).
These instructions are tool- and model-neutral. Follow them whether the work is
performed by an IDE agent, a terminal agent, a hosted coding agent, or an
assistant using repository APIs.

## Start of a session

1. Read this file and `docs/STATUS.md`.
2. Read the current task file named in `docs/STATUS.md`.
3. Read only the source, tests and docs that the task touches.
   `README.md` is the long design reference. Do not read it all.
4. Check the available working environment and permissions before choosing a
   delivery method. Do not assume that GitHub write access, a local checkout,
   build tools, or a GUI runtime are available.

## Project rules

- One task at a time. Do not rewrite working modules without a reason.
- Shared core must not depend on SDL or editor code. No SDL types in public headers.
- Report errors through `Result` / `Error`. No global mutable state.
- Every behaviour change needs a test that runs without a display.
- Never claim a build or test passed unless you ran it. Name the compiler and OS.
- Keep changes scoped to the active task. Preserve existing public contracts unless
  the task explicitly requires a change.
- Do not merge to `main`, enable auto-merge, or change repository settings.
  The owner reviews and performs the final merge.

## Working and delivery method

Choose the best method supported by the current agent's actual capabilities.
The preferred method is a normal Git branch with committed changes pushed to
GitHub. A ZIP is a fallback, not the default.

1. Start from the latest `main`. Create a clearly named task branch, for example
   `phase-8-3-advanced-movement`. Never work directly on `main`.
2. If the agent has a local repository checkout and Git access, make the changes
   in that checkout, run the checks the environment supports, commit the work,
   and push the task branch.
3. If the agent can edit the GitHub repository but has no local checkout, create
   a branch from `main` and commit the changes to that branch using the available
   repository integration.
4. If the agent has a local workspace but cannot push, leave the changes on a
   named local branch and provide a patch or ZIP containing every changed file
   with repository-relative paths. If a patch is reliable and easy to apply,
   prefer it; otherwise provide a ZIP.
5. If neither branch-based delivery nor a usable patch is supported, provide a
   ZIP as the fallback. Do not claim a remote branch exists unless it was
   actually created and pushed.
6. Do not create a ZIP when the owner can fetch the task branch directly.
7. Regardless of delivery method, include the exact PowerShell instructions
   needed for the owner to obtain the changes, configure, build, test, launch
   the runtime, and report results. Adapt the commands to the actual delivery
   method; do not give ZIP extraction steps when no ZIP is supplied.
   For a patch or ZIP, also include creating the branch from `main`, applying
   or unpacking it, committing and pushing.
8. Do not overwrite unrelated local changes. If the working tree is not clean,
   inspect and preserve existing changes. Stop only if they conflict with the
   task or make safe progress unclear.

## Validation and handoff

- Run relevant tests and builds available in the agent environment. Report the
  exact commands and results, and clearly identify anything not run.
- GitHub Actions results are useful evidence but do not replace the owner's
  Windows validation. Do not describe CI as a local Windows/MSVC test.
- Do not imply that CI ran locally or that the agent accessed the owner's
  Windows/MSVC environment or runtime GUI.
- When Windows or manual runtime validation is relevant, give concise,
  copyable instructions for the checks that remain, including the runtime
  location and task-specific manual checks when known. Do not invent paths.
- Keep fixes for validation feedback on the same task branch unless there is a
  concrete reason the owner requests otherwise.
- Before delivery, update `docs/STATUS.md` (keep it short) and append to
  `docs/PROGRESS_LOG.md`, listing anything not run.
- The owner builds and tests on Windows, then merges to `main`. Work found on
  `main` has passed on Windows, even if an older log entry says it was not run.
- Update other docs only where the task changes them.
- In `docs/STATUS.md`, name the next task and its task file, written as true
  once this work is merged. Create that task file in `docs/prompts/` from
  `README.md` when appropriate.
- At the end of each phase, review code against the roadmap before starting the
  next phase.
- Keep the reply short. End it with the next chat's prompt: the generic one, plus
  only what the repository cannot tell the next session.

## Generic prompt

> Work in https://github.com/andrewHuson86/RetroForge. Follow `AGENTS.md` and
> the active task in `docs/STATUS.md`. Inspect only relevant files, preserve
> unrelated changes, and work on a task branch. Implement the task, run
> available relevant checks, and report exact results and limitations. Do not
> merge or claim checks that were not run. Keep the reply short.

## Task-specific prompt

Use the current task file named in `docs/STATUS.md` as the source of truth.
Add only task-specific context that is not already present in the repository.
