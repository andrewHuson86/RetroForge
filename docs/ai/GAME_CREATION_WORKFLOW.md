# Game Creation Workflow

## Goal
Convert a human-readable game brief into a validated, traceable set of project assets and implementation tasks. This workflow is designed for a future orchestrator; it does not claim that the orchestrator already exists.

## Stages

### 1. Project discovery
Read the project manifest, engine capability information, supported schemas, style guide, and current asset index. Determine which asset types and operations are implemented in the target revision. Produce a capability-gap list before planning.

### 2. Interpret the game brief
Extract requirements and flag ambiguity. Capture genre, core loop, player goals, completion conditions, target platform, supported gameplay systems, visual style, camera, logical resolution, tile and sprite sizes, characters, factions, items, maps, quests, dialogue, events, audio, accessibility, localization, performance and content constraints. Record assumptions; ask the owner about decisions that affect architecture or scope.

### 3. Build the asset and dependency plan
Inventory required assets. Assign stable logical keys, then persistent engine AssetIds when the project creation mechanism supports them. Record dependencies using semantic roles and build a dependency graph. Detect missing capabilities, references, and cycles before dispatch.

Examples: animations depend on sprites; visible tiles depend on sprites; maps depend on tiles and placed object definitions. Exact roles and constraints come from docs/DATA_FORMATS.md.

### 4. Generate tasks
Create one bounded, independently reviewable task per deliverable. Split tasks when outputs need different specialist skills or independent validation. Examples include character definition, sprite sheet, animation, map layout, item, quest, dialogue, sound effect and music. Every task identifies inputs, dependencies, outputs, acceptance criteria, validation steps and completion evidence.

### 5. Dispatch specialist agents
Possible roles include game planner, narrative designer, pixel artist/animator, map designer, item/economy designer, quest/dialogue/event author, composer/sound designer, and integration/validation agent. Assign based on declared capabilities, not assumed expertise. Provide only relevant context, upstream assets, style constraints and format contracts.

### 6. Integrate and validate
Integrate outputs in dependency order. Validate each asset and then the whole project for references and consistency. Run previews, runtime checks and tests only where supported. Return failed tasks for revision and preserve revision history.

### 7. Playtest and iterate
Convert playtest findings into tasks linked to affected assets. Revalidate downstream dependents after shared assets change.

### 8. Package and hand off
Produce a project manifest, asset inventory, validation report, known-issues list, build/package evidence and reproduction instructions. Do not call a game release-ready while required checks remain unperformed.

## Orchestration requirements
A future orchestrator should support dependency-aware scheduling, capability-based assignment, task states, artifact versioning, retry limits, human approval gates, cancellation and structured failure reports. It must not overwrite a shared asset without an explicit revision decision.
