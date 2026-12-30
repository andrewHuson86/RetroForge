# AI Asset Validation and Diagnostics

## Validation layers
1. File validation: expected files exist and are readable.
2. Syntax validation: structured files parse.
3. Schema validation: fields, types, enumerations, bounds and versions match the implemented contract.
4. Asset validation: metadata and typed payload invariants hold.
5. Dependency validation: referenced IDs exist, roles are correct, and the dependency graph has no missing targets or cycles.
6. Project validation: cross-asset rules and consistency hold.
7. Preview/runtime validation: assets render, animate, play or behave correctly in a supported consumer.
8. Game validation: integrated gameplay, progression, narrative and performance meet the brief.

Not every layer is available for every asset type. Report unavailable layers rather than treating them as passed.

## Diagnostic contract
RetroForge's validation framework already defines severity, stable caller-defined codes, messages and optional asset, object, field and file context. See docs/API_CONTRACTS.md. Agent-facing reports should preserve those fields and add task/project context without changing engine diagnostic identity.

A future machine report should include report format/version, project identifier, engine revision, overall pass/fail and severity counts, diagnostics, checks performed and skipped with reasons, task IDs and covered output artifacts.

## Completion policy
An asset task passes only when mandatory checks pass and acceptance criteria have evidence. Retain and surface warnings. A project is not fully validated if a required check was skipped. Distinguish validation passed, not validated and validation failed.

## Future tooling requirements
Project tooling should expose deterministic machine-readable validation and a human-readable summary. A command such as retroforge validate <project> --json is a design example only; it must not be documented as available until implemented and tested.
