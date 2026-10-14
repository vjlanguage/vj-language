# C++ Owned Temporary Transfer

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and retained for qualified public reads.
Controlled typed-slot benefit is measured; full language acceptance and the old
lowering-test migration remain incomplete. See the five-strategy result.

## Root and replacement rule

Aggregate construction and ordinary aggregate reads produce independent values.
The checked producer subsequently copies these fresh values again when initializing
a local, global, loop snapshot, or return. Distinguish fresh owned SSA temporaries
from storage reads and borrowed receivers, then consume a fresh temporary at an
immediate ownership-transfer boundary instead of allocating another COW wrapper.

## Invariants and exclusions

Only successful record/array construction and ordinary owned reads establish a
fresh capability. Borrowed reads, local/global loads, unknown calls, phi values,
captures and resumed values do not. The capability is keyed by the emitted SSA
identity and consumed once by checked lowering; there is no runtime selector.

Local declaration initialization, global initialization, loop snapshot creation,
and return may consume immediately. Identifier assignment must still copy: its
expression returns the original input, which can remain observable while later
effects mutate the target. Moving the input into the target would alias that
expression result before a later consumer has copied it. Field/array writes
retain their existing independent-value storage contract.

No borrowed receiver changes lifetime. Root publication, GC handles, ABI values,
parameter copies and mutable local semantics remain as before. This changes
ownership transfer in the canonical compiler producer, not a benchmark path or
an alternate runtime. Unknown ownership conservatively keeps the existing copy.

## Acceptance

Exercise record/array literals, owned read initialization, identifier copy
isolation, assignment-expression isolation across later mutation, global
initialization, loops, returns and async resumption. Verify emitted host copy
counts on ordinary fixtures and allocation changes on the fixed application.
Build all five strategies, retain exact source/binary identities, and compare
ordinary equivalent old/new and Node workloads. Reject unsupported performance
claims; if no benefit is established, reconsider retention.

The design applies the explicit owned/borrowed value distinction described in
[Swift Ownership SSA](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md)
to VJ's existing COW wrapper semantics. It does not select Swift's representation
or omit required VJ mutation isolation.
