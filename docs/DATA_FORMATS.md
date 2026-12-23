# RetroForge Data Formats

## Asset definition model (Phase 2.1)
Every project asset definition has common metadata:

| Field | Meaning |
|---|---|
| id | Persistent AssetId; never derived from display name or file order. |
| kind | Concrete AssetKind identifying the definition type. |
| schema_version | VersionId identifying the data schema version. |
| display_name | Human-readable non-empty name shown by tools. |
| description | Optional human-readable description. |
| dependencies | References to other assets, each with a non-empty semantic role. |

A dependency reference contains a target AssetId and a role describing why the
dependency exists (for example, texture or animation). Metadata validation
rejects null IDs, direct self-dependencies, and duplicate target IDs. Missing
targets and circular dependencies are analyzed by Phase 2.3.

Asset definitions describe reusable project data. Runtime instances and
mutable gameplay state are separate concepts.

## JSON asset definition format (Phase 2.2)
The JSON codec stores the common metadata envelope. Typed asset payloads are
not yet part of the shared asset model. The version-1 envelope uses the format
marker retroforge.asset, a format version, and an asset object with common
metadata and dependency references.

Format rules:
- The format marker is retroforge.asset.
- Format version 1 is supported; other envelope versions are rejected.
- Asset IDs use the canonical UUID form.
- Asset kind must be a supported concrete kind.
- Schema version components are non-negative 32-bit integers; major must be >= 1.
- Display name is required. Description defaults to an empty string when omitted.
- Dependencies is a required array of asset_id and non-empty role pairs.
- Unknown object members are ignored for additive forward compatibility.
- The codec rejects malformed JSON, invalid metadata, kind mismatches, and unsupported envelope versions.
- Schema versions are preserved but not migrated.

CMake fetches nlohmann/json 3.12.0 by default; set
RETROFORGE_FETCH_NLOHMANN_JSON=OFF to use an installed package (3.11 or newer).

## Dependency graph resolution (Phase 2.3)
The resolver analyzes all registered definitions. It does not change the
serialized metadata format: dependency edges remain asset_id and role pairs.

For a valid graph, the resolver returns a deterministic dependency-first
sequence suitable for a later asset-loading stage. Missing targets are
reported with source asset ID, target asset ID, and role. Directed cycles are
reported as closed paths with the first ID repeated at the end. If any missing
target or cycle is found, the sequence is empty until the graph is corrected.
