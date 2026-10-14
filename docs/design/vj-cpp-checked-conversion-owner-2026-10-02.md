# C++ Checked Conversion Evidence Owner

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: semantic production implemented and focused tests pass.
CFG consumption, ordinary-source nullable acceptance and performance are unverified.

## Implemented boundary

The semantic checker retains already accepted, nonidentity use-site decisions as
arena-owned `ASTCheckedConversion` records. Each record borrows its source and
target types, records contextual or flow-narrowing origin, and chains preceding
adjustments. Identifier flow evidence retains the canonical storage binding.
Expression inferred types are unchanged. The record does not introduce a second
assignability policy or authorize a representation operation by itself.

The expected-context expression owner records compatible decisions at its existing
entry point, used by local initialization, returns, call arguments, record and
array contexts. Only existing callers of that owner participate; default values,
branch joins and member/index narrowing require inventory before complete coverage
can be claimed. Failed compatibility produces no contextual authorization.
Allocation failure propagates as a semantic error rather than silently discarding
required evidence. Type compatibility has not been redesigned in this stage.

Simple assignment stores its target conversion separately from expression
conversion. The expression still returns the original input type and value.
Compound assignment is not given this storage-conversion authorization.
AST construction and cloning zero the evidence pointers; session evidence and
storage bindings cannot survive a clone. Rechecking replaces the current record.
Records and canonical source objects must outlive CFG materialization.

## Removed invalid cache

Review identified two stale-context paths in the source of the old AST-pointer
expression result cache. An assignment cache hit skipped its storage conversion
rebuild. A grouping checked within a nonnull guard could keep its narrowed type
and child proof after leaving that guard. Parent pointer identity did not encode
storage mutations, scope or descendant guard dependencies.

That cache has been removed completely: lookup/add/linear search/eviction,
per-checker allocation, fields, counters and public view. Expression checking now
visits descendants in the current checking context. This is an ownership decision,
not special-case cache bypasses for assignments and grouping. Existing type
comparison and initializer-provenance stores remain separately owned; this record
does not establish the correctness of every other caching mechanism.

## Verification and scope

The resource-guarded Debug command succeeds with 172/172 checks:

```sh
scripts/maintenance/vj_build.sh test-cpp20-semantic \
  -Dcpp-solution=cpp-typed-slot-interpreter -Doptimize=Debug
```

New checks cover present/absent contextual evidence, unchanged expression type,
identifier storage ownership, ordered narrowing followed by reinjection, clone
clearing, unguarded recheck, grouping after guard exit, assignment input-type
independence and repeated assignment after target-type change. Scoped C++ review
found the original cache blockers resolved and no additional blocker. These are
semantic-owner checks, not sanitizer or all-five-backend runtime acceptance.

The ordinary nullable source regression from the preceding stage remains open:
CFG has not yet consumed these records. Do not mark this foundation as a fixed
source conversion failure, a complete checked-conversion pipeline, or a speedup.
Rust source was not modified.

## Next implementation and acceptance

Consume the checked chain in direct CFG generation in source evaluation order.
Load identifiers using canonical storage types, then materialize checked narrowing.
Materialize accepted optional absence/present injection without treating nullable
flags alone as a proof. Handle assignment storage conversion separately from its
returned input. Inventory every typed boundary and reject unsupported recorded
adjustments explicitly before effects. Preserve existing owned/COW copies,
root publication, failure propagation and suspension contracts.

Run the retained ordinary source regressions for all five flags and add each
boundary, mutation and suspension case before claiming coverage. Build all five
products from one frozen candidate and rerun retained old/new and Node comparisons
serially. Cache removal and AST/evidence memory costs must be measured; startup,
CPU, throughput and memory effects are currently unknown. Previous benchmark
products remain historical scoped evidence and are not current-source results.

[Preceding source failure and conversion design](vj-cpp-source-conversion-contract-2026-10-02.md).
[Focused validation](../plan/evidence/cpp-checked-conversion-owner-2026-10-02/semantic-validation.json)
retains commands, output and source hashes; snapshots and the checksum manifest
are in the same archive.
