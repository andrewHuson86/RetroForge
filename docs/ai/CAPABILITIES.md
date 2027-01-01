# Capability registry

`docs/ai/capabilities.json` states what this revision implements. Read it as a
file; no build or game is needed.

## Versions

- `format_version`: shape of the registry. Refuse one you do not know.
- `registry_revision`: increase it when the content changes.
- `engine_version`: must equal `retroforge::core::version()`.

## Contents

- `asset_kinds`: one entry per `AssetKind`, with codec, top-level payload
  fields, defaults of optional fields, dependency roles, validators, diagnostic
  codes and a minimal `example` document the codec accepts.
- `envelope`, `documents`, `project`, `editor`, `media`, `features`.
- `common_diagnostic_codes`: metadata and dependency graph codes.

## Interpreting it

- `maturity` is one of `maturity_levels`. `implemented` describes the format
  and validation, not runtime support: read `limitations`. Never use `planned`.
  No entry is currently `experimental`.
- `required` false means the codec accepts the field's absence. `default` is
  what it then writes; no `default` means it writes nothing.
- A role ending in `.<name>` is a prefix. `max` null means no limit. Empty
  `target_kinds` means any kind. `min` is the lowest count for any asset; the
  payload may need more.
- `diagnostic_codes` are those of the kind's source module, so kinds sharing a
  module can list codes that only the other raises.
- An example is valid on its own. Its referenced IDs do not exist, so project
  validation reports them as missing.

## Not covered

Nested fields, value constraints and enumerations (see `docs/DATA_FORMATS.md`),
codec error codes, save document contents and engine system operations.

## Keeping it true

Edit the JSON in the same change as the code. `test_capability_registry.cpp`
checks it against the codecs and sources: kinds, examples, field names and
types, required flags, defaults, validators, dependency role names and project
diagnostic codes. It does not check role counts or targets, limitations,
`documents`, `project`, `editor`, `media` or `features`, and cannot see an
unlisted optional field that the codec omits when empty.

## Asset operations

`asset_operations` in the registry lists what the C++ library
`retroforge::editor::AssetOperations` supports; the contract is in
`docs/API_CONTRACTS.md`. `test_asset_operations.cpp` checks the operation names
and `supported` flags against the code. An operation with `supported` false is
not available.
