# Semantic pack admission transaction

Status: preimplementation contract recorded before implementation. Fast/Safe
baselines confirm the owning defect; working-source repair qualification is pending.
No repaired-root, B2 or final-condition acceptance is claimed yet.

## Owning boundary and candidate root

The production reader validates the complete wire index, then allocates decoded
types, modules, AST metadata and symbol tables directly into the caller loader's
long-lived arena. Later manifest/nominal/dependency/export/canonical-collision
checks can reject. Heap-backed module and semantic symbol tables have no staged
RAII owner. The retained body-store vector owns only body metadata. A successful
repeat can also allocate redundant decoded owners while cache insertion skips
existing canonical modules. Cache publication currently calls a void insertion
operation for each module after retaining metadata.

The maintained component regression uses the production checker, serializer and
full reader, with two actual source dependencies. A separate collision-free loader
must accept the same pack/config. A second loader retains a sentinel at the final
module path and must reject without changing its cache, body owner or arena. Exact
resource bounds will be checked beyond the initial byte-total diagnostic before
claiming complete storage rollback. First fixture-generation failures are retained
as setup failures, not evidence of the candidate root.

## Mature implementation comparison

LLVM's [ORC ResourceTracker](https://llvm.org/doxygen/classllvm_1_1orc_1_1ResourceTracker.html)
assigns removal/transfer to a resource owner. Its
[bump allocator](https://llvm.org/doxygen/classllvm_1_1BumpPtrAllocatorImpl.html)
can release a whole allocation region, but bulk allocation alone does not run
arbitrary symbol-table destructors. The applicable design is a complete resource
owner plus an explicit publication boundary, not resetting a shared arena after
other accepted objects may have borrowed its memory.

| Option | Decision |
| --- | --- |
| Rewind the shared loader arena on error | Reject; heap objects still need destruction and accepted borrowers may share storage |
| Clean individual return sites | Reject; new validation branches can omit cleanup and successful duplicate hydration still retains objects |
| Retain only body metadata | Retire; it does not own decoded module tables or arena lifetime |
| Stage a complete pack allocation owner and publish one prepared cache batch | Selected candidate; implement only after baseline confirms the boundary |

## Invariants before implementation

1. One unpublished owner holds the pack arena, every constructed module's utility
   table, every semantic symbol table and body-store graph. Track a module as soon
   as it is constructed, including partially decoded modules. Destruct all heap
   owners before releasing their arena. Borrow only immutable primitive types from
   the existing TypeContext; do not create another type/value/runtime contract.
2. Decode and validate against the existing accepted cache, without publishing new
   modules, body owners, paths or arenas. Rejection leaves exact cache maps/lists,
   accepted owner pointers, caller arena chain/offsets and TypeContext registry
   unchanged. Resolution memo behavior must be audited separately.
3. Exact repeated canonical owners are reused. If no new cache member is added,
   discard the staged generation. If new members require any staged metadata,
   retain that complete generation for the existing loader lifetime. No source
   retry or relaxed owner/generation equivalence is introduced.
4. Prepare the replacement cache map and ordered member list before the commit
   boundary. Preserve existing order and pointers, append new canonical modules
   once, then transfer ownership and exchange prepared state without another
   fallible publication step. Avoid per-module cache-list scans. Preparation costs
   O(existing + incoming) membership work; no new persistent index is introduced.
5. Admission remains synchronous under the compiler-generation owner. Concurrent
   runtime readers see their immutable checked programs; no live worker may borrow
   a mutating loader. There is no new scheduler, GC root, task, effect, cancellation,
   shutdown or deoptimization owner.
6. Explicit allocation/preparation failures reject and destroy staged resources.
   Existing C++ containers under -fno-exceptions can terminate on process-wide OOM;
   do not claim recoverable OOM without an applicable tested allocation contract.
7. Replace the obsolete metadata-only retain API, rather than maintaining an adapter
   or second publication selector. Wire version/producer authentication remain
   strict; format changes are unnecessary unless the owner audit proves otherwise.

## Acceptance and migration

Acquire the positive/late-collision baseline in Fast and Safe. Add repeated reject,
reject-then-valid-load, identical reload, new-member and existing-owner preservation
controls. Exercise authenticated malformed/truncated full packs and late dependency,
nominal/export failures, keeping all payloads and expected decisions explicit.
Require exact caller storage/type/cache snapshots on rejection. Use allocator/leak
instrumentation or direct destructor witnesses for heap ownership; arena equality
alone cannot prove symbol-table release. Preserve cached primitive state.

Then qualify the ordinary source/checked-provider/program/AOT and invalidation
matrices, product/database, HTTP/Blog, promotion and applicable lifecycle controls
on fresh producer identities. Keep correctness and performance evidence separate.
No Node comparison until complete replacement correctness. A scoped resource-owner
repair cannot alone close B2, G4, lifecycle or performance acceptance.

Placement: compiler package admission. Backend/automation benefit is deterministic
recovery after rejected metadata and bounded repeated composition. Agent benefit is
one inspectable resource/publication boundary. Complexity cost is one transient
allocation owner and one prepared membership batch; runtime improvement is unknown.

## Acquired baseline

Both Fast and Safe accept the collision-free full pack, then reject the same pack
with the last canonical owner occupied. Cache membership stays 1 -> 1, while the
caller arena grows from 3,418 to 6,447 used bytes: 3,029 retained bytes per first
rejected attempt. The complete component command fails at the storage invariant.
Raw products/inputs/setup failures are retained under
`docs/plan/evidence/pack-transaction-20261019T033145Z`. This is correctness/resource
retention evidence, not application memory or Node performance acceptance.

## Claimed executable owner authentication

A follow-on full-pack baseline on Fast changes the claimed program bytes while
retaining the real produced semantic pack. validate_artifacts rejects it, but the
non-entry full reader admits it and changes cache membership from zero to one.
The reader currently exempts every non-entry APPLICATION pack from aggregate
validation, then grants executable ownership when the aggregate name is nonempty.
The source thus explains the observed disagreement between the two admission APIs.
Raw failure: aggregate-red.stderr in the same cohort, before the following repair.

Before implementation: application tooling packs may omit an executable claim and
remain declaration-only. Every nonempty aggregate claim must authenticate its
checked-program header, exact byte fingerprint and size, independent of whether
entry_path is supplied. Executable application entry still requires an aggregate.
Use the existing authenticated artifact reader contract; no selector or adapter is
introduced. Reject before type/module allocation, cache publication or effects.
The regression must show a damaged claim rejected, no published owner, recovery
with original program bytes, and normal source/provider/program/AOT compatibility.
