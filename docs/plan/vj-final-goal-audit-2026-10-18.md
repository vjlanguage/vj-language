# Final-goal ownership and acceptance audit — 2026-10-18

This audit applies the user's original eight conditions without changing them.
It replaces the current acceptance count, not the implementation scope of the
historical October 15 audit. Two conditions are accepted; six remain unproven.
This is not 25 percent of development effort or a delivery estimate.

## Audited implementation and evidence

Current exact products are ReleaseFast
`ee2a2927d39993cc380ec28d0a4db18fd30ac2c0327441d19ea7d642d367262b` and
ReleaseSafe
`e741dee919100b8408bc3a5d84659cef7e9e2ec45704509bbea4353320bba91d`,
macOS arm64. No product/compiler/runtime implementation changed in this audit.
The authenticated predecessor is
`docs/plan/evidence/host-callable-composition-20261018T133159Z/`.
Current acquisition:
`docs/plan/evidence/ordinary-owner-audit-20261018T134026Z/`.

The root `build.zig` supplies `build/context.zig`'s default `src/main.cpp`
driver to `runtime.addSteps`. The production graph in `build/runtime.zig`
links compiler-only frontend support and the component implementation; the old
VM, workflow scheduler, bytecode executor and old runtime owner are not selected.
All four ordinary execution routes in `src/main.cpp`—explicit artifact, valid
adjacent artifact, build-and-run, and source compilation—call
`vj_cpp_product_run_component`. They converge through
`VjCppProductSession::initialize_component` on `ComponentProductSession::create`
and `ComponentJobRuntime::create`. The latter owns the checked program, heap,
reference roots, tasks, environments, module globals, host executor, tier catalog
and scheduler. HTTP is a coordinator over that same runtime generation.

This is direct source/build ownership inspection, not an inferred complete call
graph from text search. Captured build-info, defined-symbol lists and linked
libraries corroborate the current product identity. Both binaries expose the
component runner and have no defined `vj_vm_` symbols. Symbol absence alone would
not prove owner retirement; the complete ordinary dispatcher and selected build
owner are the primary evidence. Shared compiler parser/analyzer code remains;
G1 does not require deleting all historical frontend code or claiming a release
for every untested platform.

Both full service gates were acquired again in `services-fast` and
`services-safe` in the audit cohort. Each contains
source/program/AOT Express, Blog migration, Blog API and Blog worker execution:
12 clean exits and 240 validated responses per configuration. Source phases
show source checking/lowering; artifact phases show digest/admission without
source compilation; all show the same component heap/scheduler owner. Values,
headers, business checks and database effects are validated by the retained
service oracle. Complete application/input/error equivalence remains open.

A separate C++ reviewer inspected the ownership paths and Safe evidence and
found no specific gap preventing G1/G2 ownership acceptance. This review did not
claim new builds, performance parity or completion of the remaining conditions.

## Original-condition dispositions

| Original condition | Current disposition | Evidence and exact limit |
|---|---|---|
| 1. Legacy architecture no longer owns the ordinary product path | Accepted | Root production build and all four ordinary execution routes converge on the replacement component owner; current Fast/Safe binaries and real backend traces agree. Shared frontend source is not a second runtime owner. |
| 2. Express-shaped HTTP and VJ Blog use the unified package/runtime model | Accepted | Both current products execute Express and actual Blog migration/API/worker in source/program/AOT through that single checked runtime model. This is model integration, not closure of all application semantics or performance. |
| 3. All five mechanisms operate as coordinated tiers | Unproven in full | Shared tier owner and current 12 target JIT/trace plus 18 HTTP computation observations exist; complete representative backend promotion/fallback/invalidation interaction acceptance is not established. |
| 4. Semantic packages, artifacts, promotion, fallback and invalidation are correct | Unproven | Current scoped package, host, method/constraint and content-invalidation proofs exist; complete dependent/default/recursive/nullable, decoded private-caller/host and generation interactions remain open. |
| 5. Lifecycle, cancellation, GC, host effects and shutdown pass | Unproven | Current product/database, service cancellation and computation shutdown controls pass in their stated populations. Historical reset attribution and full lifecycle/GC/effect/shutdown coverage remain open. Do not relabel an unattributed historical probe as a confirmed runtime failure. |
| 6. Source-cold and artifact startup pass independently | Unknown quantitative acceptance | No current equivalent Node comparison cohort is accepted. |
| 7. Throughput, p95, CPU and memory pass independently | Unknown quantitative acceptance | No current equivalent quantitative cohort is accepted. |
| 8. Every result has current, reproducible, equivalent evidence | Unproven for whole goal | Scoped evidence is authenticated; remaining correctness and equivalent performance results do not exist. |

G moves from 0/8 to 2/8 through this ownership audit and current evidence, not
through newly implemented functionality. B remains two open known blocker
families. P remains zero accepted categories and six unknown. No Node comparison
ran, and the complete replacement correctness gate remains closed. All scopes
remain attached to their recorded producer, source, package and workload identity.
