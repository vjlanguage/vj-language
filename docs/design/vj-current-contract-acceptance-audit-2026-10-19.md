# Current package and lifecycle acceptance audit

Status: acceptance protocol before additional acquisition. No runtime or language contract changes are proposed.

## Purpose and authority

The original mainstream-language objective requires current package/artifact/promotion/fallback/invalidation correctness (G4) and lifecycle/cancellation/GC/host-effect/shutdown correctness (G5). A sequence of scoped repairs does not establish either complete condition. This audit maps concrete obligations to owning code, executed assertions, ordinary product workloads and remaining gaps. Requirement counts are acceptance inventory, not development percentages or estimates of remaining effort.

The ordinary products and 43-case package/service populations in the sealed initializer-authority cohort remain current only while their exact source, producer, SDK and consumed-input identities match. Reuse those immutable records by authenticated reference. Do not rerun a complete build or duplicate the entire evidence tree to write an audit. Additional guarded GC/scheduler targets are required because the latest build executed product/database/parser targets, not these dedicated root and control-flow gates.

## Obligation inventory

| ID | Required boundary | Acceptance evidence to inspect |
|---|---|---|
| P1 | Transitive semantic validation precedes effects | Uncalled invalid bodies, declaration/manifest ownership and source-authority negatives |
| P2 | Exact package/module/function/global identity | Independent imported signatures, nominal identities, shared globals and alias/export controls |
| P3 | Import graph and initializer authority | Diamond/shared-once, dormant modules, module generations, exact root membership/order |
| P4 | Portable checked package closure | Cross-package functions, defaults, constraints, methods, closures and nested nominal controls in all ordinary lanes |
| P5 | Checked program and AOT artifact admission | Producer/source identity, malformed/truncated/forged wire, source-free restoration and native image checks |
| P6 | Artifact invalidation and canonical reload | Changed provider/module/package/producer, stale references, collisions and repeated admission |
| P7 | Transactional publication and allocation failure | Rejection preserves accepted loader/storage; failure sweeps and recovery |
| P8 | Promotion and fallback preserve one checked state | Actual promotion, bounded quanta, partial native cursor, deoptimization/retirement and cancellation |
| L1 | Task/request cancellation has exact identity and scope | Matched post-reset HTTP/native events, no pre-reset terminal state, unrelated request progress |
| L2 | Physical effects retire independently of cancellation notification | Active SQL and SQLite busy operations; lease/writer/cleanup state before external contention release |
| L3 | Cancelled effects stay absent and subsequent work succeeds | Retained SQL state, same-database recovery and transaction rollback |
| L4 | Scheduler call/Await/spawn and environment ownership | Dedicated maintained scheduler targets, interleaving and exact lifecycle assertions |
| L5 | Precise managed roots, safepoints and reclamation | Dedicated GC targets plus actual native/rooted/trace/handoff component assertions |
| L6 | Host completion/failure keeps managed values and resource owners valid | Product/database host boundaries, result publication failure and retained managed results |
| L7 | Shutdown stops admission, drains/aborts active work and retires owners | Ordinary HTTP computation drain cases, database active/busy shutdown, clean process exits |
| L8 | Failure paths and ownership release | Allocation-failure recovery, generation/compilation retirement and whole-component heap diagnostics |

This inventory organizes the original requirements; it does not replace them. A row remains open if its cited execution does not exercise the stated boundary. Do not accept a row from a function name, success marker alone, a copied verdict, or absence of a discovered bug. Distinguish source-level proof, current executable evidence and ordinary application evidence. Do not add undefined universal coverage requirements unrelated to the declared product contract.

## Cancellation evidence rules

`NativeDatabaseOperations::cancel` emits `cpp.database.operation.cancelled` after requesting cancellation, before all physical retirement has necessarily completed. An HTTP abort and that event cannot alone prove lease, writer or cleanup release. Pair ordinary request-level evidence with executed native retirement assertions and retained database effects. Verify identities, trace process, ordering, pending socket observation, lack of earlier completion, independent request status/body/headers, and absence of the cancelled row.

The historical reset acquisition predates timestamps and completion witnesses. Its recorded paths are currently absent from this checkout; historical audits describe an expired-probe reproduction but cannot uniquely attribute the original failure. Preserve that uncertainty. Do not label the historical failure repaired, reconstruct its missing witnesses or let passing retries erase it. Separately decide whether current cancellation obligations pass using current deterministic controls. Historical non-attribution is not evidence of a current runtime defect and is not a requirement to infer unknowable past events.

## Scope, safety and publication

This is verification tooling and acceptance documentation for backend/automation reliability and agent diagnosis. It adds no core API, selector, adapter, owner or migration. Production values, GC, scheduler, effects, fallbacks and concurrency remain unchanged. Tooling must be read-only for sealed parents, retain failures, bind exact source/products before and after additional acquisition, use existing guarded shared build roots and confirm child/group retirement. Budgets precede acquisition in the contract-audit cohort.

Publish only supported row dispositions with explicit gaps and provenance. Closing a diagnostic sub-item does not close a blocker family or G4/G5. No Node comparison is permitted until the complete replacement correctness gate passes; all six performance metrics remain unknown during this audit.
