# Phase 14.3 — Event and trigger data model

Read the Phase 14 requirements and current architecture, API and data-format
contracts. Inspect Phase 14.1/14.2 interfaces and existing serialization and
validation patterns.

## Scope

Implement definitions and codecs only; do not execute events.

- Event definitions with stable IDs, ordered typed action definitions, optional
  variables and execution configuration.
- Trigger definitions with notification categories, actor/source filters,
  conditions, one-shot/repeatable policy, target event references and
  persistence policy.
- Composable AND/OR/NOT conditions, including reputation value/level,
  quest state, step/objective state, inventory, statistics, variables and
  world-state predicates.
- Typed event payload/context references and validated action parameters.
- References to immutable project assets and runtime-owned definitions.
- Versioned serialization and validation for all definitions.

Runtime-created definitions must be representable without inserting or
modifying immutable asset-registry entries. Do not hard-code dependencies on
concrete reputation or quest implementation classes.

## Tests and completion

Test codecs, schema/version handling, malformed conditions, invalid references,
typed parameter validation, filters and runtime-owned definition data.
Do not implement the interpreter or trigger dispatch in this task.
