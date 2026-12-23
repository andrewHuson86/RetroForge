# RetroForge Data Formats

## Asset definition model (Phase 2.1)

Every project asset definition has the following common metadata:

| Field | Meaning |
|---|---|
| `id` | Persistent `AssetId`; never derived from display name or file order. |
| `kind` | Concrete `AssetKind` identifying the definition type. |
| `schema_version` | `VersionId` identifying the data schema version. |
| `display_name` | Human-readable non-empty name shown by tools. |
| `description` | Optional human-readable description. |
| `dependencies` | Zero or more references to other assets, each with a non-empty semantic role. |

Dependency references contain the target `AssetId` and a role describing why
the dependency exists (for example, `texture` or `animation`). The model
rejects null IDs, direct self-dependencies, and duplicate target IDs within one
definition. Missing-target and circular-dependency analysis belongs to the
asset reference resolution milestone.

Asset definitions describe reusable project data. Runtime instances and
mutable gameplay state are separate concepts and are not stored in
`AssetDefinition` or `AssetRegistry`.

## Serialization

Phase 2.1 defines a format-independent `IAssetDefinitionCodec` boundary.
The JSON representation, required-field policy, unknown-field policy,
schema compatibility behavior, and concrete round-trip format are specified
in Phase 2.2. No JSON dependency or serialized file format is introduced by
the asset model milestone.
