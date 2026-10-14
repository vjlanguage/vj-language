# VJ Long-Lived Retention Audit — Closures, Collections, Module Caches, Native Handles

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-025.1`  
**Status:** Audit complete for the four named surfaces. Tasks/futures/errors/
suspended state remain `025.2`. Retention fixtures remain `025.3`. Finalizers /
pinning / write barriers / roots remain `025.4`. Unresolved ownership issues
become finite tasks in `025.5`.

## Scope

Inventory **where heap values and OS-backed native state stay reachable** past
a single statement, and classify each site as intentional product retention,
caller-owned registry, or leak risk. Resource-handle product ownership stays
in `019.*`; this audit is about GC/root and registry lifetime, not inventing
new close APIs.

Hard-real-time refusal: `FOUNDATION-012`. Diagnostics: `023.*`.

## Classification legend

| Class | Meaning |
|---|---|
| **I** | Intentional runtime retention for correct semantics |
| **C** | Caller-owned; leak if `close`/`*Free` omitted (`019` protocol) |
| **R** | Registry / cache retained until teardown or unload |
| **L** | Known or suspected over-retention / missing release path |

## 1. Closures and upvalues

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Open upvalue list | `VjStack.open_upvalues` → marked in `vj_vm_collect_garbage` | **I** | Alive while any open local is captured; closed by `vj_stack_close_upvalues` on return/pop |
| Closed upvalue payload | `VjUpvalue.closed` | **I** | Retained while any closure referencing the upvalue is reachable |
| Call-frame closure | `VjCallFrame.closure` marked each GC | **I** | Frame lifetime only |
| Closure object graph | Closure → upvalue array → captured values | **I** | Ordinary GC reachability; cycles must not pin via host roots |
| Native closure cells | `g_native_closure_cells` / `vj_closure_retain` / `vj_closure_runtime_cleanup` | **I**/**R** | Native env cells retained for callable lifetime; cleanup on process/native teardown |
| Task-captured closures | Future/owner roots (`vm_task_mark_future_roots`) | **I** | Owned by task/future until close/release (`025.2` deep dive) |

**Audit finding:** Closure retention is rooted through stack frames, open
upvalues, and reachable closure objects. No separate immortal closure table
exists on the VM path. Native cells are process-scoped registries that must be
released on callable death / runtime cleanup — not via VJ `defer` alone.

## 2. Collections

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Typed Map/Set slots | `vj_typed_maps` / `vj_typed_sets` + `vj_stdlib_collections_mark_roots` | **C**/**R** | Historical audit classified the integer handle as caller-owned. Source re-audit (2026-09-25) found process-global slots without VM identity or destroy-time cleanup; cross-VM root isolation and teardown are unresolved. See [runtime value-boundary redesign](../design/vj-runtime-value-boundary-redesign-2026-09-25.md#typed-collection-stale-value-path). |
| String map/set/vec | Compatibility int registries | **C** | Same pattern; `*Free` required |
| Native typed maps | `g_native_typed_maps` in `vj_native_runtime.cpp` | **C**/**R** | Bits stored in slot; freed by native free / registry teardown |
| Array/object values inside collections | Marked via collection root walk | **I** | Retained only while the owning collection slot is live |

**Audit correction (2026-09-25):** The earlier claim that typed Map/Set slots
are swept at VM teardown is not supported by the current source. The VM destroy
path has no typed-collection cleanup call, and the slots/root visitor are
process-global. Explicit `typedMapFree` / `typedSetFree` releases a live slot,
but does not establish safe behavior when the owning VM is destroyed or when
another VM uses the integer. Do not use the earlier teardown-sweep statement
as implementation evidence. The typed collection ownership model is reopened
by the concrete cross-VM lifecycle finding linked above; the compatibility
string collection handles remain a separate audit item.

## 3. Module caches

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Compile/load module cache | `VJModuleCache` / `module_cache_get` | **R** | Modules retained for resolve/reload graph; not VM GC objects |
| VM constant cache | `vm->constant_caches[]` marked in GC | **R**/**I** | Materialized string/type constants live for the loaded module's VM lifetime |
| Object type field-name strings | `VjObjectTypeCache.field_names` | **R** | Marked with constant cache |
| Incremental/run cache dirs | Host filesystem cache (`VJ_RUN_CACHE_DIR`) | **R** | Outside heap; not a GC root |

**Audit finding:** Module constant caches are **intentional immortal roots for
the duration of a loaded module**. Unloading a module without dropping its
`VjModuleConstantCache` entry would over-retain (candidate for `025.5` if an
unload API ships without cache drop). Today, process/VM destroy clears them.

## 4. Native handles (non-task)

Scoped to handles that retain heap or OS state outside task futures (`025.2`).

| Site | Path | Class | Retention rule |
|---|---|---|---|
| Sockets / process opaque objects | GC objects + optional finalizer (`019.3`) | **C** | Explicit `close`; finalizer is leak-safety only |
| DB connection/result ints | Domain registries | **C**/**R** | `close` / `resultFree`; abandoned sweep on destroy |
| Net middleware error records | `vj_stdlib_net_mark_roots` | **R** | Host-plugin typed errors marked until cleared |
| Returned host roots | `vm->returned_roots[]` | **I** | Between host return and push/release |
| Current exception chain | `vm->current_exception` payloads | **I** | Until cleared / caught |
| Pinning | `gc_pin` / VM pin | **I** | Explicit pin outlives ordinary unreachability until unpin |

**Audit finding:** Native/OS handles follow `019` ownership. The GC mark set
additionally roots stdlib registries (net, collections) so stored VJ values
inside those registries cannot be swept while slots are live — correct, but
means a forgotten free keeps an entire entry graph alive (**C** leak shape).

## Cross-cutting retention graph (VM collect)

Order as implemented in `vj_vm_collect_garbage`:

1. Value stack  
2. Call-frame closures  
3. Open upvalues  
4. Globals  
5. Returned roots  
6. Task future roots (`025.2`)  
7. Module constant caches  
8. Stdlib net + collections registries  
9. Current exception chain  

Anything only reachable from unmarked heap is swept. Anything only held by a
live registry or cache survives even if no VJ local names it.

## Leak-risk summary (for later owners)

| Risk | Surfaces | Next owner |
|---|---|---|
| Forgotten `typedMapFree` / `typedSetFree` / DB free | Collections, DB | `025.3` fixtures; `025.5` if product gap |
| Closure capturing a collection handle without free | Closures + collections | `025.3` |
| Module constant cache after hypothetical unload | Module caches | `025.5` if unload ships |
| Task/future retained closures | Tasks | `025.2` |
| Finalizer vs pin interaction | Opaque handles | `025.4` |

## Explicit non-goals of 025.1

- Fixing leaks found here (root-cause fixes land under the listed owners).
- Auditing task/future/error/suspend graphs (`025.2`).
- Adding retention fixtures (`025.3`).
- Claiming hard pause or RSS bounds from root counts (`FOUNDATION-012`).

## Verification

`scripts/checks/language/check_vj_long_lived_retention_audit_contract.py` verifies this audit
against mark-root anchors in `src/vm/vm.cpp`, collection mark roots, module
constant-cache retention comments, and native typed-map / closure registries.
