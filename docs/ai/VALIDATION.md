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

## Validation workflow

`validation_workflow.hpp` in `editors/framework` is a C++ library with no command
line. The caller reads and writes task files.

| Function | Effect |
|---|---|
| `validate_task` | Reloads assets and reports; changes no task. |
| `validate_and_record` | Also appends the report to the task's history. |
| `request_revision` | From `review`: records, then returns the task to `ready`. Needs an error attributed to the task. |
| `complete_task` | From `review`: records, then completes. Refuses `failed`, and `not_validated` unless the caller accepts it. Acceptance evidence is still required. |
| `revalidate` | Records reports for the changed, producing and downstream tasks in `review` or `complete`; lists the others in `not_run`. Changes no status. |

Checks: `task_document`, `task_dependencies`, `output` (one per declared output),
`output_content` (media, always unavailable) and `project` (every engine
validator). `output` runs the asset's codec, metadata, payload and reference
checks. A declared `validation` step of kind `schema` or `asset_references` with
target `outputs` is covered by these. Any other step runs the validator the caller
registers for its kind in `ValidationOptions`, or is reported `unavailable`.
Acceptance criteria and preview, runtime and game layers are not judged.

### Report format

`ValidationReport::to_json` writes `format` `retroforge.validation_report`,
`format_version` 1:

| Field | Meaning |
|---|---|
| `project`, `task_id`, `revision` | What was validated. |
| `outcome` | `failed` if any check failed, else `not_validated` if any did not run, else `passed`. |
| `check_counts`, `severity_counts` | Totals by state and severity. |
| `checks[]` | `check`, `target`, `state` (`passed`, `warning`, `failed`, `skipped`, `unavailable`), `reason` if not run, `findings[]`. |
| `findings[]` | `id`, `severity`, `code`, `message`, `asset_id` (or null), `object_type`, `file`, `field`, `task_id`, `agent`. |
| `downstream` | Tasks that depend on this one's work. |
| `resolved` | Finding IDs in the last recorded report that a check which ran no longer finds. |

A finding ID is built from check, code, asset, file and field. `task_id` is the
task under validation for its own output checks, otherwise the first task whose
outputs list the asset or file, or empty. A history record is
`{"revision": n, "validation": <report>}`; a revision request's reason names the
finding IDs, and a later report lists them in `resolved`.

Codes added by the workflow: `validation.output.missing`,
`validation.output.mismatch`, `validation.output.outside_project` and
`validation.task.not_ready`.

Not in the report: engine revision. A command such as
`retroforge validate <project> --json` does not exist.
