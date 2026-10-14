# VJ `run` Artifact Selection Inventory

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-22
Status: `RUN-REBUILD-001` evidence; this is not a completion claim.

## Decision table

| Current branch or mechanism | Current behavior | Intended product | Decision |
| --- | --- | --- | --- |
| Adjacent startup image/artifact selection | Tries a source-free artifact before source compilation | `startup-image` | Keep, but make validation one authenticated operation |
| `run_cache_is_valid` plus `run_load_cached_module_graph_from_manifest` | Reads entry manifest and restores cached graph | `bytecode-cache` | Keep as the only bytecode-cache admission path |
| Installed semantic pack loading | Restores dependency interfaces/types before entry analysis | `source-fast` interface layer | Keep and make mandatory for packaged stdlib/dependencies |
| Application semantic pack loading | Restores project interfaces but still needs source implementation owners | `source-fast` interface layer | Keep; remove any full-graph implementation fallback from ordinary run |
| `run_materialize_module_bytecode_cache` in foreground | Plans and compiles dirty module closure | `vj prepare` / explicit build | Remove from ordinary `vj run` unless no source-fast owner can execute |
| `run_prepare_application_source_implementations` | Hydrates source implementation owners on demand | `source-fast` first-use compiler service | Keep only as one owner/job boundary; remove duplicate loader paths |
| `run_prepare_profiled_source_implementations` | Hydrates a profile-selected set | Startup producer optimization | Move out of foreground run; profile must feed a background compiler service |
| Detached module-cache prewarm | Forks/launches compiler process during or after run | Background cache production | Keep only as explicit producer, never as an execution dependency |
| `VJ_RUN_PREHYDRATE_APPLICATION` | Hydrates complete application graph before execution | Legacy eager source mode | Retire from product path; retain only diagnostic test control temporarily |
| `VJ_RUN_PREWARM_PROFILE_ONLY` | Rebuilds selected module set with profile state | Experimental producer mode | Replace with the unified compiler-service job protocol |
| `run_prepare_module_cache_only` | Explicitly compiles module cache | `vj prepare` | Keep as explicit command, not implicit `run` behavior |
| `run_prepare_entry_cache_only` | Explicitly compiles entry cache | `vj prepare --entry` | Keep as explicit command, not implicit `run` behavior |
| Watch-mode persistent graph | Retains source/AST/semantic graph between restarts | Development server product | Keep isolated from ordinary `run` |
| Per-function lazy bytecode provider | Compiles a body when first called | First-use implementation | Replace with per-module artifact job and body subset materialization |
| Legacy serialized event/request compatibility APIs | Converts typed transport through serialized values | Compatibility | Freeze and remove from canonical hot path |

## Current branch count and risk

The ordinary source path currently carries independent state for cache enablement,
cache readiness, active prewarm, deferred producer ownership, startup-image
publication, semantic-pack ownership, application-source hydration, watch mode,
lazy bytecode, explicit prehydration, and native tier admission. These flags
form multiple partially overlapping state machines rather than one artifact
selector. That is the primary architectural defect.

The selector must be replaced by one result:

```text
SourceFast(entry, interfaces, firstUseCompiler)
BytecodeCache(entryArtifact, dependencyArtifacts)
StartupImage(image, processLocalHandoff)
ExplicitPrepare(request)
WatchGraph(graph)
```

No execution branch may infer a product from a combination of environment flags
after selection. Environment variables may request diagnostics or an explicit
product, but cannot create a second hidden product.

## Required replacement

Implement `VjRunArtifactSelection` with:

- one authenticated probe;
- one rejection reason enum;
- one source identity and toolchain identity;
- one explicit fallback rule;
- one producer ownership token;
- one execution contract for each product.

Then delete the redundant booleans and route all callers through the selector.
The deletion is required because keeping the old state machine alongside the
new selector would preserve the same ambiguity that caused the current cold
startup regressions.

## Evidence used

- `src/main.cpp`: run flags, cache admission, semantic-pack loading,
  foreground materialization, lazy source hydration, and detached prewarm.
- `src/runtime/application_runner.cpp`: linked artifact and startup-image
  execution boundary.
- `include/vj/run_prepared_selector.hpp`: adjacent/prepared artifact probing.
- `scripts/benchmarks/run_vjblog_api_baseline.mjs`: source, cache, linked, and
  prepared benchmark lane definitions.

## First deletion applied

`src/main.cpp` no longer promotes “one or more installed module-pack artifacts
were found” to `run_has_cached_module_graph` during an ordinary source launch.
Those artifacts remain available to the lazy/source-fast provider, while only a
complete authenticated entry cache may select the bytecode-cache product.
Explicit module-cache preparation and explicit full-graph hydration retain
their separate behavior. This removes the accidental foreground whole-graph
materialization branch from normal `vj run` selection.

The same audit found a second duplicate producer: when automatic startup-image
publication was enabled, the ordinary source run also launched a detached
module-cache producer before the current process had finished serving. That
producer competed with the foreground VM and made a warm source run slower.
The default now skips that duplicate producer; it remains available when the
caller explicitly requests detached prewarm or when images are disabled and a
module-cache product is actually required.
