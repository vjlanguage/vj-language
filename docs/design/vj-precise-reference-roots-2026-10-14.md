# Checked generation root maps and dead reference slots

Date: 2026-10-14. Status: implemented; scoped correctness and ordinary-workload acceptance passed. Full replacement and performance acceptance remain unknown.

The array pressure reproduction has a checked before-Append map excluding the
predecessor array, but prune_roots deliberately leaves every reference-bearing
flag initialized. Collection cannot reclaim that array, so a three-entry heap
fails despite only the String and updated array being live. Fix this owning
root contract; no larger-heap workaround, benchmark path or GC selector is added.

[LLVM's nonrelocating safepoint rule](https://www.llvm.org/docs/Statepoints.html#simplifications-for-non-relocating-gcs)
requires live reference locations. [Go's GC guide](https://go.dev/doc/gc-guide)
describes tracing from roots and live heap cost. VJ already has checked SSA/local
backward dataflow, edge-specific phi transfers and initialized typed slots.
Compare retaining all references until frame retirement with coupling these
maps to the complete immutable body and clearing dead flags at quiescence. Select
the latter. No collector representation or moving-reference protocol is changed.

## Publication and execution invariants

- Demand a complete function plan before publishing a map; a provisional lazy
  body may never become a cached root authority. The map retains its exact
  immutable CheckedFunctionTables owner. The active cursor must use that same
  body and frame plan; map/body, dimensions and cursor point mismatches fail
  before any initialization flag changes. Captures are read from the checked
  generation snapshot after body publication; immutable prefix indices cannot
  be guessed from another package or generation.
- Construct maps transactionally under the existing per-function publication
  mutex. OOM leaves no attempted/value/error half-publication and can retry.
  Successful structural rejection remains failed admission. No background
  compiler sees mutable roots or heap state. No second root cache is added.
- Before collection validate every active cursor, then clear every dead slot's
  initialization flag, including reference-bearing slots. Raw words may remain
  but are inaccessible and not roots. Do not clear flags in unbound or failed
  frames, whose cleanup protocol conservatively enumerates initialized state.
- Map uses include direct/indirect callable and all call/host/aggregate operands,
  local loads/stores, closure capture locals and terminal values. Phi uses are
  predecessor-specific and destination kills are simultaneous. Unknown opcodes
  reject map publication. Remove the no-boundary all-live analysis mode: every
  complete body uses the same backward dataflow and opcode admission.
- Pending effects keep their inputs; parent calls remain at the call cursor until
  completion, child frames/root owners retain transferred values. Await inputs,
  continuation resume values, captured shared cells, globals and owned task/product
  results retain their independent rooted owners. Native helpers never collect;
  their committed cursor determines the next checked map after native returns.
- Collection leases exclude execution/host reentry, scratch use and mutation.
  Map construction failure occurs before pruning. Cancellation and shutdown
  retire frames with their existing owners. Artifact maps rebuild from complete
  authenticated bodies; no serialized root-pointer format or native ABI changes.
  Current producers/artifacts must be rebuilt and identified.

## Acceptance and disposition

First reproduce dead predecessor retention under three-entry pressure. Verify
interpreter and promoted native, String payload survival, old array reclamation,
one retry and exact output. Exercise root-map OOM retry and complete owner binding.
Retain reference phi/loop, pending call/host, captured/shared closure, await/resume,
failed producer, cancellation and retained-result regressions through the scoped
scheduler/GC gates; strengthen missing coverage when gate results reveal gaps.
Run Fast/Safe product, scheduler/GC, product/compiler owner, middleware and Blog
GA, then current ordinary workload and separate source/artifact acquisitions.
No Node comparison before full replacement correctness. Report uncovered cases
and all independent performance gaps without converting scoped checks to full
language, tier or release acceptance.

Runtime-core placement fixes backend/automation temporary aggregate retention
and exposes one root contract for agent diagnosis. Complexity is one retained
body identity and transactional map publication; a runtime reference exemption
is removed. Memory/throughput effects remain unquantified until measured.

## Verified evidence and limits

Evidence: `../plan/evidence/precise-reference-roots-20261014T121145Z/`.
The three-entry predecessor-array failure now passes for interpreter and promoted
execution: the dead array is reclaimed, the live String payload survives and the
pending append retries once with exact output. Reference phi swaps collect at
quiescent points in source/artifact and interpreter/promoted lanes. Root-map OOM
leaves publication retryable. Shared String cells and Task-held String closure
capture regressions are now in maintained scheduler/GC gates. Test setup uses
always-active requirements in Fast builds; retained fixture/setup failures are
separated from the original runtime retention failure.

Fast/Safe product, scheduler/GC, owner/compiler-owner, middleware and Blog GA pass;
C++ review reports no findings. Five current ordinary runs each validate 65 full
responses. A separate ordinary configured rate-limit window validates 2,048
successful responses and one expected denial, traverses four collection attempts,
checks unchanged logical SQLite contents and exits zero. Collection diagnostic
coverage was previously absent: historical zero counters did not prove no GC.
The added scope covers root admission through cleanup, including failed attempts;
its inclusive CPU is not isolated collector CPU or response CPU.

The maps prune checked SSA/local initialized flags. Independently owned captured
cell bindings and unbound/failed frames retain their existing conservative root
protocol. This is not proof of precise retention for every runtime owner, complete
five-tier acceptance, or memory/throughput parity. Current source and artifact
startup cohorts are separate; internal listener timing is not full application
ready/first-response acceptance. Node comparisons remain blocked by the incomplete
replacement correctness gate, and every independent Node ratio remains unknown.
