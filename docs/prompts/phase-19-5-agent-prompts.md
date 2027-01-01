# Phase 19.5: agent prompts and role definitions

Build Step 19.5 in README.md "Phase 19". Start from `docs/ai/`.

## Scope

- A versioned prompt library in `docs/ai/prompts/` with the roles the README
  lists, plus shared orchestration, review and integration instructions.
- Each prompt: objective, inputs, discovery, permitted actions, output,
  dependencies, acceptance criteria, handoff, and how to report blockers and
  unsupported needs.
- Use `docs/ai/capabilities.json`, `docs/ai/TASK_FORMAT.md` and the asset and API
  contracts. Do not describe planned features as implemented.

## Checkpoint

Every listed role has a concise prompt, and any task or asset examples pass the
existing parsers in a test.
