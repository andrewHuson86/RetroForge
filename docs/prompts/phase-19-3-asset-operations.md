# Phase 19.3: structured asset operations

Build Step 19.3 in README.md "Phase 19" (structured asset operations
interface). See also `docs/ai/CAPABILITIES.md` and `docs/API_CONTRACTS.md`.

## Scope

- A library API to create, read, update, validate and query assets, using the
  shared codecs, validators and dependency resolver.
- Reuse the project loading and safe saving in `editors/framework`.
- Structured results with stable error codes; unsupported operations, including
  media import and export, are reported.
- Update `docs/ai/capabilities.json` to match.

## Checkpoint

Updates keep asset IDs and unrelated files, failures return diagnostics, and the
contracts are documented and tested without a display.
