# C++ Access-Chain Borrowing

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and retained for the qualified public-read
workload. Controlled typed-slot performance improves; full-goal acceptance is
incomplete. See the result document for costs and limits.

## Ownership rule

Aggregate reads currently allocate independent COW handle entries, including
temporary receivers that are only used to read another field or array length.
The replacement rule distinguishes an owned expression result from a borrowed
receiver within an uninterrupted, checked access chain. The endpoint still
produces the normal independent value when it escapes into an assignment,
return, call argument, capture, or continuation.

Eligible chains start at an identifier and contain checked record members or
array indexing. Index expressions must be integer literals or identifiers.
Calls, mutations, conditional evaluation, and suspension are ineligible. This
conservative structural proof applies to arbitrary user types and routes; it
does not select application names or benchmark inputs.

## Runtime and compiler boundary

Compiler-owned record/array read operations gain a distinct borrowed-read
identity. The operations retain layout, arena, field/index and argument checks
and return existing handles without mutation or allocation. No public VJ API is
added. Only checked lowering decides when to emit them; regular reads keep
independent-value semantics.

Borrowed receivers remain rooted SSA values. Host transitions protect argument
roots, and result roots must protect the returned child handle before later
collection. No C++ pointer into resizable heap storage escapes. A borrow cannot
cross source effects or suspension. The final owned read materializes the usual
copy before any escape; scalar endpoints and array length need no aggregate
copy. Existing parameter/local copies are outside this phase.

## Acceptance

Verify nested records and arrays, layouts, bounds, GC survival, and mutation
isolation of escaping results. Reject use of the structural proof across an
effectful index expression. Exercise async callers and nested captures through
ordinary product fixtures. Build and compare all five C++ strategies using the
fixed equivalent workload; retain a same-session old/new control. A diagnostic
allocation reduction alone is insufficient performance acceptance. If controls
show no useful benefit or a material regression, remove the candidate.

The mechanism follows explicit ownership/borrowing reasoning described by
[Swift Ownership SSA](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md).
It is an application to VJ's existing value/GC contract, not a transplant of
Swift's representation. Full aggregate headers, effect-aware parameter borrowing,
native async and route indexing remain separate unresolved design boundaries.
