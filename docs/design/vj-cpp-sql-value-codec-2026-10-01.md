# Checked SQL value conversion

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Ownership and schema

SqlValueCodec binds the checked SqlValue declaration by nominal provenance,
variant names, exact payload kinds and registered layouts. Its five alternatives
are Null, Bool, Integer, Float and String. Discriminants and declaration order
are obtained from the checked graph rather than assumed. Canonical unbounded
parameter-array and nested row-array layouts must be present. The codec owns only
arena identity, layouts and tags; it retains no frontend or semantic pointers.
Every operation requires the bound ValueStore owner.

Parameters are inspected using the checked array and variant owners, then copied
into detached SqliteValue data. Native strings preserve explicit lengths and NUL.
Integer and Float payloads use bit casts, preserving full signed integer range and
binary64 bits. Native rows are converted to the declared variants and typed arrays
only on the execution thread. Empty rows and result sets remain ordinary arrays.
No dynamic Any representation or source-specific branch is introduced.

## Publication and failure

No native worker receives ValueStore handles. Invalid owners, generations, arrays,
variant schemas or payload kinds fail before SQL submission. Native detached
parameters outlive collection of the source input. Published string bytes are
copied into owned source storage. Failed publication leaves intermediates
collectible and returns no result. The current value owner does not collect midway
through this allocation sequence; automatic allocation-triggered GC would require
explicit construction roots before changing that contract.

## Verified scope

The B component build and cpp-sql-value-codec regression pass. Tests reverse
variant order and use nonsequential signed discriminants, exercise Null, Bool,
minimum Int64, negative floating zero, embedded NUL and empty rows, reject wrong
record and foreign owner inputs, preserve native detached text after collection,
reject stale handles, and reject a checked schema whose Float payload is Int.
Read-only review found no actionable issue. Evidence:
`docs/plan/evidence/cpp-sql-value-codec-2026-10-01.json`.

Query Task submission, connection-wait admission, publication into awaiting source
functions, nullable database failures, transactions and close are still pending.
The complete application remains blocked at Query operation 47. These component
results do not establish application performance; all five metrics remain Unknown.
