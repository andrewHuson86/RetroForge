# Phase 14.9 — Crafting and object combination

Read README.md "Step 14.9" and the crafting sections of `docs/ARCHITECTURE.md`
and `docs/DATA_FORMATS.md`. Inspect inventory, currency, character, skill, quest
and event contracts.

## Scope

Versioned recipe definitions with validation and a JSON codec; a query that
reports what is missing without changing state; atomic execution with retained,
consumed or damaged tools; optional costs and requirements; output capacity;
notifications for quests and triggers. Recipes need two or more inputs (README;
the roadmap says two). Consider smaller slices.

This is the last Phase 14 step: review Phase 14 against the roadmap when done.

## Completion

Cover the Step 14.9 checkpoint headlessly, run available Debug and Release
builds/tests, update the docs and record exact checks and limitations.
