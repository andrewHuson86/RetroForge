# Core API Contracts

## Result and errors
- Error carries an ErrorCategory, stable machine-readable code, and human-readable message.
- Result<T> represents either a value or Error; check it before accessing value() or error().
- Result<void> represents success without a payload or failure with Error.
- Accessing the inactive alternative throws std::logic_error.

## Logging
- Engine and shared modules may accept an ILogger& from their owner.
- ILogger::write is the sink contract; concrete sinks are outside this milestone.
- The message view is valid only for the duration of the call unless copied.

## Identifiers
- AssetId is a 128-bit UUID-shaped identifier in canonical lowercase 8-4-4-4-12 form.
- AssetId::generate produces a random version-4 UUID and reports entropy-source failures through Result.
- AssetId::parse validates the canonical layout and accepts upper- or lowercase hexadecimal digits.
- EntityId is a distinct 64-bit runtime identifier; zero is invalid/default.
- VersionId is a semantic version triple. Asset, entity, and version IDs support comparison and hashing.

## Math and common enums
- Vec2i and Vec2f provide basic two-dimensional arithmetic.
- RectI, RectF, and BoundingBox use positive-area intersection semantics; touching edges do not intersect.
- Negative rectangle dimensions and inverted bounding boxes are invalid.
- Color stores 8-bit RGBA channels; alpha defaults to 255.
- Axis, Direction2D, and AssetKind are shared classification enums.

## File and resource utilities
- FileSystem reads text files as bytes; it does not perform encoding conversion.
- Text writes report failures through Result; atomic replacement uses platform-supported same-directory replacement.
- Directory creation is idempotent for existing directories. Enumeration returns sorted paths.
- Extensions are lowercase and include the leading dot.
- Project resource resolution canonicalizes candidates and rejects paths outside the project root, including existing symlink escapes.
- Resource paths need not exist; callers must check existence separately.

## Shared asset model
- AssetMetadata contains stable AssetId, concrete AssetKind, schema VersionId, display name, description, and dependency references.
- Validation rejects null IDs, unknown kinds, schema major version zero, blank names/roles, null/self dependencies, and duplicate dependency IDs.
- AssetDefinition is an immutable-facing polymorphic definition contract, distinct from mutable runtime instances.
- IAssetDefinitionCodec defines the format-independent serialization boundary.
- JsonAssetDefinitionCodec reads/writes the version-1 retroforge.asset JSON metadata envelope. It rejects unsupported envelope versions and kind mismatches; schema migration is not implemented.
- The JSON codec serializes common metadata only; typed payloads are deferred.
- AssetRegistry owns immutable-facing definitions keyed by AssetId, rejects invalid/duplicate registration, and reports missing lookups.
- Registry enumeration is deterministic by ascending AssetId. The registry is not internally synchronized.
- AssetDependencyResolver::resolve analyzes every registered definition without modifying the registry. For a valid graph it returns a dependency-first order, with ascending AssetId tie-breaking.
- Missing references include source ID, target ID, and semantic role. Cycles are deterministic closed paths with the first ID repeated at the end.
- If missing references or cycles exist, dependency_order is empty rather than exposing a partial load order.
- Diagnostics are sorted deterministically. The registry must not be mutated during resolution.
