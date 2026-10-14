# Stage12.2 Incremental Run Graph Plan

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Move `vj run` from whole-entry recompilation after any source change to module-closure recompilation driven by a persisted dependency graph and per-module bytecode cache.

## Final Stage Contract

Stage12.2 is complete only when all of the following are true:

1. `vj run` persists a canonical module graph for the current entry program.
2. `vj run` persists reusable per-module bytecode artifacts.
3. a changed file causes only its dirty module closure to rebuild.
4. unchanged modules are reused from cache instead of recompiling from source.
5. exported-API changes widen the dirty closure correctly.
6. watch-mode restart uses the same incremental planner as direct `vj run`.

## Required Pipeline Shape

The intended pipeline is:

1. load the last persisted module graph snapshot for the entry program
2. detect changed source files
3. compute the dirty closure:
   - always include directly changed modules
   - include reverse dependents when a dependency export/API fingerprint changes
4. rebuild only dirty modules into per-module `.vjbc` artifacts
5. relink the current entry execution module from dirty and reused module artifacts
6. execute the relinked bytecode

## Required Persistent Artifacts

Stage12.2 needs a run-cache shape that survives process restart:

- canonical entry manifest
- per-module manifest records
- direct import edges
- reverse dependency edges or enough data to rebuild them cheaply
- source fingerprint
- compile-input fingerprint
- exported-API fingerprint
- per-module `.vjbc` path
- final linked entry `.vjbc` path or equivalent relink artifact

## Phase 0 Baseline: Current `vj run` Ownership Map

The current `vj run` cache boundary is still one whole-entry artifact:

- cache key owner: `src/main.cpp::run_compute_cache_key()`
  - the `.vjbc` and `.meta` filenames are keyed only by `VJ_VERSION_STRING` plus the canonical absolute entry path
  - the cache key does not include dependency content, exported API shape, or per-module compile identity
- cache freshness owner: `src/main.cpp::run_cache_is_valid()`
  - warm reuse is accepted only when the manifest version matches, the current `vj` binary stamp matches, and every persisted `dep` line still matches on-disk `mtime` plus `size`
  - this is stamp validation, not content hashing
- coarse cache boundary: `src/main.cpp::run_cache_paths()`, `src/main.cpp::run_cache_write_manifest()`, `src/main.cpp::run_execute_bc_module()`
  - one entry-scoped `.vjbc` plus one entry-scoped `.meta` are the only persisted run-cache artifacts today
  - there is no persisted per-module bytecode, graph manifest, reverse-dependency index, or relink artifact yet

Current owners for the Stage12.2 freeze item:

- source hashing and cache identity
  - `src/main.cpp::run_compute_cache_key()` owns the persisted cache filename identity for `vj run`
  - `src/main.cpp::run_cache_is_valid()` owns freshness checks for the entry binary and every persisted dependency stamp
- module discovery
  - `src/semantic/semantic_analyzer.cpp` drives import discovery by calling `module_loader_load()` during semantic analysis
  - `src/module/module.cpp::module_loader_load()` owns canonical path resolution, cache lookup, source loading, and recursive import-module discovery
  - `src/main.cpp` registers the CLI entry module through `module_loader_register_cli_module()` after semantic analysis so the entry joins the same canonical loader-owned ready set
  - `src/module/module.cpp::module_loader_collect_ready_modules()` owns enumeration of the finalized ready-module set used later by run-cache manifest writing
- dependency persistence
  - `src/main.cpp::run_cache_write_manifest()` owns all persisted dependency state for `vj run`
  - today it writes:
    - one `version` line
    - one `binary` stamp line for the `vj` executable
    - one `dep` line for the entry file
    - one `dep` line per ready module collected from the loader
    - one `sfp` line per canonical module path storing the current source-content fingerprint
    - one `edge` line per canonical direct-import relationship in the current entry graph
    - one `rdep` line per canonical reverse-dependency relationship derived from those direct edges
    - one `afp` line per canonical module path storing the current exported-API fingerprint
- bytecode serialization
  - `src/main.cpp` owns whole-entry bytecode emission through `bc_emit_module(ir_module)`
  - `src/codegen/bytecode_serial.cpp::bc_write_file()` and `bc_read_file()` own persistence of the single cached `.vjbc`
  - `src/codegen/bytecode_serial.cpp::bc_serialize()` and `bc_deserialize()` own the binary file format itself
- final link/load ownership
  - `src/main.cpp` owns the full entry-oriented compile pipeline: parse -> semantic -> IR -> `bc_emit_module()`
  - `src/main.cpp::run_execute_bc_module()` owns the execution boundary by loading exactly one `BCModule` through `vj_vm_load_module()` and then running it with `vj_vm_run()`
  - there is no separate Stage12.2-style relink step yet; after any source change the compile path still rebuilds one whole entry module before execution
  - watch-mode currently reuses this same whole-entry execution boundary and only uses manifest `dep` lines to decide which paths to watch before restarting the loop

## Phase 0 Contract: Persisted Stage12.2 Run-Cache Layout

Stage12.2 should replace the current flat `<key>.vjbc` plus `<key>.meta` cache pair with one entry-scoped cache directory that owns all persisted graph and artifact state for exactly one canonical entry program:

- cache root:
  - keep `src/main.cpp` as the cache-root owner and continue to honor `VJ_RUN_CACHE_DIR`, defaulting to `.vj-run-cache`
- entry cache directory:
  - path: `<cache-root>/<entry-key>/`
  - `entry-key` remains the stable entry-program identity and must be derived from `VJ_VERSION_STRING` plus the canonical absolute entry path
  - all persisted Stage12.2 artifacts for one entry program must stay under this directory so unrelated entry programs cannot overwrite each other
- path identity rule:
  - every manifest record that names a module must use the canonical absolute module path already owned by `module_loader_load()`
  - filenames inside the cache directory must never embed raw source paths; they must use a deterministic module key derived from the canonical absolute module path so path separators and case-normalization rules do not leak into filenames

Within one `<entry-key>/` directory, the cache layout contract is:

- `entry.manifest`
  - the single authoritative entry-scoped manifest
  - owns:
    - manifest format version
    - `VJ_VERSION_STRING`
    - canonical absolute entry path
    - current `vj` binary stamp
    - direct-import graph summary for the entry program
    - reverse-dependency summary or equivalent dependent lists
    - the canonical path to the relinked entry artifact
    - the set of per-module manifest records expected for this entry graph
  - this file replaces the current role of the flat `<key>.meta` file
- `modules/<module-key>.manifest`
  - one manifest per canonical module path in the entry graph
  - owns:
    - canonical absolute module path
    - module key
    - source fingerprint
    - compile-input fingerprint
    - exported-API fingerprint
    - direct dependency module keys
    - reverse dependency module keys if persisted here instead of only in `entry.manifest`
    - canonical path to the module bytecode artifact
  - these records are the durable identity layer for dirty-closure planning
- `modules/<module-key>.vjbc`
  - one reusable bytecode artifact for exactly one canonical module path
  - ownership is per-module only; it must never contain a silently relinked whole-entry program under a module filename
- `linked/entry.vjbc`
  - the relinked execution artifact for the current entry program
  - this is the only artifact that `run_execute_bc_module()` should load after Stage12.2 relink work lands
  - it may be rebuilt from a mix of reused clean module `.vjbc` files and freshly rebuilt dirty module `.vjbc` files without changing per-module artifact identity

Non-overlap rules for this layout:

- `entry.manifest` owns graph-wide facts; module manifests do not duplicate ownership of the entry path or the final relink artifact path except by reference
- `modules/<module-key>.manifest` owns per-module fingerprints and dependency membership; `modules/<module-key>.vjbc` owns only serialized bytecode bytes
- `linked/entry.vjbc` is never treated as a reusable per-module artifact
- a module key collision is a cache-identity bug; the contract assumes one canonical module path maps to exactly one module manifest path and one module bytecode path inside an entry cache directory

Artifact ownership for implementation work that follows:

- `src/main.cpp` should own entry-directory selection, `entry.manifest`, and `linked/entry.vjbc`
- module graph enumeration should continue to come from the module loader's canonical ready-module set
- per-module manifest population should be fed by semantic/module ownership data but persisted through the Stage12.2 run-cache layer
- `src/codegen/bytecode_serial.cpp` remains the owner of `.vjbc` file serialization format for both per-module and relinked-entry artifacts

## Phase 0 Contract: Invalidation Rules

Stage12.2 invalidation must classify every cache decision into one of three outcomes:

1. direct-module rebuild only
2. dirty reverse-dependent closure rebuild
3. relink-only or fully warm reuse with no source recompilation

This contract is driven by canonical module-path identity plus three persisted facts per module:

- source fingerprint
  - changes when the module source bytes change
- compile-input fingerprint
  - changes when non-source compile inputs that affect this module's bytecode identity change
  - examples include the `vj` binary/runtime stamp, parser/semantic-affecting stage format version, or other explicit module-owned compile inputs once Stage12.2 persists them
- exported-API fingerprint
  - changes only when the module's externally visible interface changes in a way that can affect dependents

### Canonical Classification Rules

- missing module record or missing module artifact
  - if `modules/<module-key>.manifest` or `modules/<module-key>.vjbc` is absent for a module in the current entry graph, that module is dirty
  - if the missing module is needed by the current entry graph, the entry artifact cannot be reused as-is and must be relinked after required rebuilds
- source fingerprint changed but exported-API fingerprint unchanged
  - classify as a content-only change local to that module
  - rebuild exactly that module
  - do not dirty reverse dependents only because the implementation changed
  - reuse clean dependent module `.vjbc` artifacts
  - relink the entry artifact if the changed module participates in the current entry graph
- exported-API fingerprint changed
  - classify as an API change
  - rebuild the changed module
  - compute the reverse-dependent closure from persisted graph metadata and mark every reachable dependent module dirty before execution
  - rebuild the entire dirty closure, then relink the entry artifact
- compile-input fingerprint changed while source fingerprint is stable
  - treat this the same as a local module dirtiness event for the owning module because its bytecode identity changed
  - if the exported-API fingerprint remains unchanged after rebuild, do not widen beyond the module itself
  - if the exported-API fingerprint also changes, escalate to the reverse-dependent closure rule

### Reverse-Dependent Closure Rule

- the dirty-closure seed set starts with every module whose source, compile-input, manifest identity, or bytecode artifact is stale or missing
- reverse dependents are added only for modules whose exported-API fingerprint changed or whose previous exported-API fingerprint is unavailable
- closure expansion must use canonical module-path identity and the persisted reverse-dependency data for the current entry graph
- unrelated sibling modules that are neither directly dirty nor reachable reverse dependents must stay clean and must not be rebuilt

### Relink And Reuse Rules

- fully warm reuse
  - reuse `linked/entry.vjbc` directly only when:
    - the `vj` binary stamp still matches
    - the current entry path still resolves to the same canonical entry program
    - every required module record exists
    - every required module source fingerprint, compile-input fingerprint, and exported-API fingerprint still matches the persisted manifest state
    - every required per-module `.vjbc` artifact exists
- relink-only reuse
  - rebuild no module source when every required module manifest and per-module `.vjbc` artifact is still valid but `linked/entry.vjbc` is missing, stale, or built against an older entry-level link state
  - in that case, relink `linked/entry.vjbc` from the clean per-module artifacts and execute it
- rebuild plus relink
  - if any module is dirty, rebuild only the dirty set implied by the rules above, reuse clean module artifacts for the rest, then relink one fresh `linked/entry.vjbc`

### Product-Honesty Constraints

- a known changed-file set is never enough to call a run incremental; the rebuilt set must be the actual dirty closure produced by these rules
- exported-API uncertainty is conservative only at the dependent boundary:
  - if the old or new exported-API fingerprint for a changed module is unavailable, treat that module as an API change and dirty its reverse dependents
- unconditional whole-entry recompilation is not an allowed fallback for ordinary leaf edits once Stage12.2 implementation begins

## Explicit Non-Goals

Stage12.2 does not require:

- live in-process replacement of modules inside a running VM
- bytecode-level patching of already-loaded closures
- native build graph parity with `vj run`
- speculative semantic reuse across incompatible API changes

## Risk Notes

The highest-risk correctness areas are:

- canonical path identity drift
- stale dependent modules after exported-API changes
- graph mismatch between cold run and watch-mode restart
- linker ownership duplication if reused module artifacts are not relinked consistently

Stage12.2 should therefore prefer:

- explicit fingerprints
- explicit graph persistence
- explicit dirty-closure logging
- restart-safe incremental rebuilds before any future VM hot-swap work
