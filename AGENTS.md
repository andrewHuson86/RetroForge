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
   `phase-8-3-advanced-movement`, using only letters, digits and hyphens. Never
   work directly on `main`.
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
7. Name a patch or ZIP exactly after its branch: `<branch>.patch` (made with
   `git format-patch`) or `<branch>.zip`. A first delivery applies to `main`. A
   later fix on the same branch contains only the changes since the last one.
   Prefer a patch; a ZIP cannot delete files.
8. Do not overwrite unrelated local changes. If the working tree is not clean,
   inspect and preserve existing changes. Stop only if they conflict with the
   task or make safe progress unclear.

## The owner's test script

The owner keeps `genericStepRunPowershell.ps1` in the repository root. Git ignores
it, so it cannot be read from the repository. From a clean tree it:

1. Updates `main`, then switches to `<branch>` (local or on `origin`), or creates
   it from `main`.
2. Applies `<branch>.patch` or `<branch>.zip` from Downloads, if present, and
   renames the file so it is not applied twice.
3. Configures with the `windows-msvc` preset, then builds and tests Debug and
   Release, stopping at the first failure.
4. Shows `docs/MANUALTESTS.md`, launches both the Release runtime and editor 
    and asks whether to continue.
5. Pushes the branch.

It does not open a pull request or merge. In the reply, give only the invocation:

```powershell
.\genericStepRunPowershell.ps1 <branch>
```

Add other PowerShell commands only for what the script cannot do, such as a
Debug runtime check or a new dependency. If a task changes the presets, paths or
steps above, say so and give the change the script needs.

## Manual tests

A change that adds or alters behaviour that can be checked in
`retroforge_runtime.exe` must update `docs/MANUALTESTS.md` in the same delivery.
Describe what to do and what should happen. Keep earlier checks that still apply.

## Validation and handoff

- Run relevant tests and builds available in the agent environment. Report the
  exact commands and results, and clearly identify anything not run.
- GitHub Actions results are useful evidence but do not replace the owner's
  Windows validation. Do not describe CI as a local Windows/MSVC test.
- Do not imply that CI ran locally or that the agent accessed the owner's
  Windows/MSVC environment or runtime GUI.
- Say which Windows and manual checks remain. Put manual runtime checks in
  `docs/MANUALTESTS.md` rather than repeating them in the reply.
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
