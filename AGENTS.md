# Rules for AI sessions

RetroForge is a modular C++20 2D game development system (SDL3, CMake, Catch2).

## Start of a session
1. Read this file and `docs/STATUS.md`.
2. Read the current task file named in `docs/STATUS.md`.
3. Read only the source, tests and docs that the task touches.
   `README.md` is the long design reference. Do not read it all.

## Rules
- One task at a time. Do not rewrite working modules without a reason.
- Shared core must not depend on SDL or editor code. No SDL types in public headers.
- Report errors through `Result` / `Error`. No global mutable state.
- Every behaviour change needs a test that runs without a display.
- Never claim a build or test passed unless you ran it. Name compiler and OS.

## End of a session
- Update `docs/STATUS.md` (keep it short) and append to `docs/PROGRESS_LOG.md`.
- Update other docs only where the task changes them.
- List anything that was not run.
- The owner builds and tests on Windows, then merges to `main`. Work found on
  `main` has passed on Windows, even if an older log entry says it was not run.
- In `docs/STATUS.md`, name the next task and its task file, written as true once
  this work is merged. Create that task file in `docs/prompts/` from `README.md`.
- Include all changed files in the zip, with repository-relative paths.
- In the reply, give PowerShell commands to branch from `main`, unpack the zip,
  build, test, run, commit and push, naming the branch and any manual checks.
- End with the next chat's prompt: the generic one, plus only what the
  repository cannot tell the next session.

## Generic prompt
> Clone https://github.com/andrewHuson86/RetroForge, branch main. Read AGENTS.md
> and docs/STATUS.md, then do the next task. Give me a zip of changed files, and
> keep the reply short.

## Review
At the end of each phase, review code against the roadmap before starting the next.
