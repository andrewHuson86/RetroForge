# Phase 12 review

Read: `README.md` Phase 12 and section 18, the Phase 12 sections of
`docs/ARCHITECTURE.md`, `equipment*`, `character*` and their tests.

## Do
- Review Phase 12 against the roadmap and fix defects, with tests.
- Decide where character event references go (section 18; expected with Phase 14).
- Decide whether `Inventory::add` needs to know about worn items. A caller can
  still add a copy of a worn instance; `Character::serialize` then fails.
- Decide whether entities' `HealthComponent` and `StatisticsComponent` should be
  synchronised with `Character`, which holds its own values.
- Mark Phase 12 done in `docs/DEVELOPMENT_ROADMAP.md`.

## Done when
Debug and Release pass, docs are updated and the next task file exists.
