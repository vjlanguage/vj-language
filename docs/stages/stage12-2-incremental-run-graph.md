# Stage12.2 Track: Incremental `vj run` Module-Graph Rebuilds

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Goal

Finish the `vj run` transition from entry-oriented recompilation to dirty-closure recompilation:

- direct source edits mark changed modules precisely
- exported-API changes widen rebuild scope correctly
- unchanged modules reuse cached module bytecode
- watch-mode uses the same incremental planner and preserves reusable semantic/module state across safe source-change restarts

## Current State

- whole-entry cache reuse exists when no source changed
- watch-mode startup is service-first: the persisted entry cache starts `vjblog` in about 105ms
- cached module artifacts load and execute as one VM module graph, with dependency initializers run in AST import order
- source-only edits rebuild only their bytecode closure; a representative leaf edit rebuilt 1 of 204 modules and reused 203
- exported-API edits widen the bytecode closure through reverse dependencies; the representative `paging.vj` edit rebuilt 30 and reused 174 modules
- after the initial post-cache change builds the persistent semantic graph, subsequent source-only module edits reload only that module and skip entry parsing plus whole-graph semantic analysis
- entry edits and exported-API edits deliberately rebuild semantic state before applying the correct reverse-dependency bytecode closure
- watcher attribute events are fingerprint-filtered before reload so unchanged source does not trigger an empty rebuild

## Phase 0: Freeze The Current Contract

- [x] freeze the current `vj run` compile/cache ownership map in the Stage12.2 plan and confirm the exact owners for:
  - source hashing
  - module discovery
  - dependency persistence
  - bytecode serialization
  - final link/load ownership
  - Task file: [01-freeze-run-contract.md](stage12-2-tasks/01-freeze-run-contract.md)
- [x] define the persisted Stage12.2 run-cache layout for:
  - entry manifest
  - per-module manifests
  - per-module `.vjbc`
  - relinked entry artifact
  - Task file: [02-define-cache-layout.md](stage12-2-tasks/02-define-cache-layout.md)
- [x] define the invalidation contract that distinguishes:
  - content-only changes local to one module
  - exported-API changes that must dirty reverse dependents
  - Task file: [03-define-invalidation-contract.md](stage12-2-tasks/03-define-invalidation-contract.md)

## Phase 1: Persist Graph And Fingerprint Metadata

- [x] persist canonical direct-import edges for the current entry graph into the Stage12.2 run-cache manifest
  - Task file: [04-persist-direct-import-edges.md](stage12-2-tasks/04-persist-direct-import-edges.md)
- [x] persist enough reverse-dependency data to compute a dirty closure without reparsing the full graph first
  - Task file: [05-persist-reverse-dependency-data.md](stage12-2-tasks/05-persist-reverse-dependency-data.md)
- [x] persist a stable per-module source fingerprint keyed by canonical module path
  - Task file: [06-persist-source-fingerprint.md](stage12-2-tasks/06-persist-source-fingerprint.md)
- [x] persist a stable per-module exported-API fingerprint suitable for dependent invalidation
  - Task file: [07-persist-export-api-fingerprint.md](stage12-2-tasks/07-persist-export-api-fingerprint.md)

## Phase 2: Extract Reusable Module Bytecode Units

- [x] extract one reusable compile entrypoint that emits bytecode for exactly one canonical module path without rebuilding unrelated modules
  - Task file: [08-extract-single-module-bytecode-compile.md](stage12-2-tasks/08-extract-single-module-bytecode-compile.md)
- [x] teach `vj run` cache to read and write per-module `.vjbc` artifacts keyed by fingerprints instead of relying only on a whole-entry cache artifact
  - Task file: [09-add-per-module-bytecode-cache.md](stage12-2-tasks/09-add-per-module-bytecode-cache.md)
- [x] load the executable entry module and reused module artifacts as one VM module graph
  - Task file: [10-relink-entry-from-module-cache.md](stage12-2-tasks/10-relink-entry-from-module-cache.md)

## Phase 3: Compute Dirty Closures Correctly

- [x] implement dirty-closure planning for source edits so a leaf-module content change rebuilds the changed module and no unrelated clean sibling modules
  - Task file: [11-implement-leaf-dirty-closure.md](stage12-2-tasks/11-implement-leaf-dirty-closure.md)
- [x] widen the dirty closure correctly when a dependency exported-API fingerprint changes so reverse dependents never execute stale bytecode
  - Task file: [12-implement-api-change-closure.md](stage12-2-tasks/12-implement-api-change-closure.md)
- [x] print incremental run statistics showing at least:
  - changed modules
  - dirty closure size
  - rebuilt modules
  - reused modules
  - relink result
  - Task file: [13-add-incremental-run-stats.md](stage12-2-tasks/13-add-incremental-run-stats.md)

## Phase 4: Watch-Mode Integration And Closure

- [x] switch `vj run --watch` bytecode compilation from unconditional root rebuild to the same Stage12.2 dirty-closure planner used by direct `vj run`
  - Task file: [14-switch-watch-to-incremental-planner.md](stage12-2-tasks/14-switch-watch-to-incremental-planner.md)
- [-] Vite-style zero-downtime HMR that keeps the VM, listening sockets, and active connections alive is not a supported contract in this release scope.
  - `vj run --watch` recompiles only the affected module closure and can reuse persistent semantic/module state, but source changes still enter a controlled application restart boundary. The runtime stops active servers before graph restart; users must treat watch mode as a development convenience rather than a connection-preserving production deployment mechanism.
- [x] prove one leaf-module edit rebuilds only the affected closure while unchanged sibling modules reuse cached bytecode
  - Task file: [15-prove-leaf-edit-incrementality.md](stage12-2-tasks/15-prove-leaf-edit-incrementality.md)
- [x] prove one exported-API edit expands the dirty closure correctly and still avoids unrelated whole-entry recompilation
  - Task file: [16-prove-api-edit-incrementality.md](stage12-2-tasks/16-prove-api-edit-incrementality.md)
- [x] close Stage12.2 with one final audit covering:
  - cold run
  - warm run
  - watch-mode leaf edit
  - watch-mode exported-API edit
  - Task file: [17-stage12-2-closure-audit.md](stage12-2-tasks/17-stage12-2-closure-audit.md)

## Non-Negotiable Rules

- If a blocker is really in the VJ language/runtime/tooling layer, fix that root cause there first.
- Do not call whole-entry recompilation "incremental" just because the changed-file set is known.
- Do not count docs-only queue reshaping as progress unless it closes the current checkbox itself.
- Do not hide stale dependent-bytecode bugs behind cache invalidation that simply drops back to unconditional full recompilation.

## Completion

Stage12.2 is complete only when:

- `vj run` rebuild cost follows the dirty module closure rather than the full entry graph
- exported-API changes widen the closure correctly
- watch-mode uses the same incremental planner
- and the closure audit is green

The final audit proves the incremental source-only closure path and the exported-API semantic fallback path. It does not claim a persistent-VM or connection-preserving hot-reload guarantee.
