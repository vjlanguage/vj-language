# C++ global preparation boundary

Status: implemented and verified as a shared runtime component. Full product
submission and current five-strategy application acceptance remain incomplete.
This record is not a startup or throughput measurement.

## Owning defect and selected contract

`ProgramInstance::append_globals` previously reserved and immediately published
the new slots and layout in the same call. It could not join a submission whose
function, type, literal and host preparations might still fail. The current
`prepare_globals` creates a serialized owning `PreparedGlobals` lease.

Preparation validates the exact direct successor layout token and a larger slot
count, constructs the lease, and reserves slot capacity geometrically. Accepted
layout, values, initialization flags, roots and slot count stay unchanged. Existing
slots remain readable and writable on the serialized owner. No candidate slots
are exposed. Allocation failure propagates; a reserve failure unwinds the guard.
Destruction abandons preparation. Capacity changes are allowed during preparation.

Commit appends pre-reserved zeroed, uninitialized slots, publishes the immutable
layout and releases the guard. No initializer or user effect runs. Commit is
idempotent; destroying an older committed lease cannot release a successor's
guard. The existing append entry point uses the same implementation. Exact
layout matching is unchanged: old, sibling, foreign and skipped revisions do not
become accepted merely because their prefix slot types coincide.

`ProgramInstance` is explicitly noncopyable. Moves remain available for construction
and transfer when no active lease exists. An active lease borrows the instance;
the instance must remain alive at the same address until commit or abandonment.
The future product session must own and pin it. This is a precondition, not a
runtime check that detects an invalid move. Concurrent access is unsupported.

Backend/automation value: rejected submissions can abandon new global storage
before initialization. Agent value: preparation, publication and effects have
separate contracts. Placement: C++ runtime infrastructure. Complexity cost: one
serialized lease and an explicit owner lifetime; no new language syntax or
standard-library feature.

## Evidence and review

The acquisition completed 18 commands, including ordinary and ASan/UBSan
compilation and execution, plus a fresh Release Typed build and four component
tests. Eight test executions passed. Each command's ownership receipt confirms
child reaping and process-group retirement. Copied project inputs were unchanged
after acquisition. The C++ and generic source reviews found no remaining
actionable findings; reviewers did not run the tests independently.

| Gate | Evidence | Result |
|---|---|---|
| Global lease lifecycle | Ordinary, ASan/UBSan, actual Typed fixture | Passed |
| Prepare allocation failure | Both scalar unaligned `new` positions; rollback and retry | Passed |
| Commit allocation interception | Scalar unaligned `new` forbidden during repeated commits | Passed |
| Existing runtime interfaces | Actual Typed function append and scheduler submission tests | Passed |
| Rust/Cargo isolation | 3,399 pinned files match the prior baseline | Passed within pinned scope |

The allocation fixture does not intercept array or aligned allocations. It covers
the current standard-container preparation path, not every possible allocator.
Lifecycle assertions cover unchanged accepted state, abandonment, competing
preparation rejection, idempotent commit, retained old committed objects,
successor guard preservation, preserved managed/function roots, exact lineage
rejection and stable old values. The existing radix layout tests retain large
prefix and long extension coverage. Allocation-shape checks are not application
performance results.

[Acquisition records](../plan/evidence/cpp-global-preparation-2026-10-04/) (unavailable)
retain the script, source copies and hashes, environments, compiler-emitted
repository dependency records, logs, receipts and executed binary hashes. The
capture is unsealed: SDK, LLVM and vendored dependency completeness is not
qualified. Rust verification does not inventory newly created unlisted files.

## Remaining integration

The common product transaction still needs retained authenticated frontend
declarations and nominal issuance, aggregate/literal and host preparations,
scheduler staging and a revision authority for old code. New functions that use
new globals must be checked against the candidate layout without publishing it.
This lease alone does not change the compiled program's layout or authorize old
code to use an expanded instance. Ordinary source, interactive and debug product
routes must be qualified after those boundaries are joined.

The preceding five-strategy function results predate this global change; they are
not transferred to this generation. New Node ratios are unknown. Full combined
selected-product and equivalent benchmark evidence remains required.
