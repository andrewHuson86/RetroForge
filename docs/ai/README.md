# AI Agent Readiness

RetroForge is intended to support a production workflow in which a game design is translated into structured work, specialized agents create game content, and automated tools validate and integrate the results.

This directory supplements the engine documentation:
- AGENTS.md: repository-wide rules for coding agents.
- docs/STATUS.md: active engineering task.
- docs/DATA_FORMATS.md: source of truth for implemented serialized formats.
- docs/API_CONTRACTS.md: implemented public API behavior.
- docs/DEVELOPMENT_ROADMAP.md: completed and planned engine work.

## Core principles
1. Describe reality. Mark capabilities implemented, partial, planned, or experimental. Never infer runtime support from a file extension or roadmap entry.
2. Prefer machine-readable contracts: asset schemas, task schemas, capability manifests, and validation reports.
3. Keep identity stable. Use persistent asset IDs and explicit references, never display names or file order.
4. Make dependencies explicit, with semantic roles.
5. Validate at asset and project boundaries.
6. Make failures actionable with stable codes and precise context.
7. Separate structured definitions from binary media.
8. Preserve human review and owner control over acceptance and release.

## Documents
- CAPABILITIES.md and capabilities.json: what this revision implements.
- AGENT_GUIDE.md: agent discovery and operating rules.
- GAME_CREATION_WORKFLOW.md: translating a brief into a dependency-aware plan.
- ASSET_PRODUCTION_GUIDE.md: category-specific production expectations.
- TASK_FORMAT.md: task contract for orchestration and workers.
- VALIDATION.md: validation stages and diagnostic expectations.
- prompts/: versioned role prompts and shared agent instructions.

## Maturity
These documents establish requirements and workflow; they do not claim that a complete orchestrator, command-line validator, JSON Schema catalog, generator, or editor automation API already exists. Implemented formats and actual APIs remain authoritative.
