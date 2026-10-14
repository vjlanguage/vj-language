# Indexed C++ Record Storage

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented shared runtime storage, checked type layout binding, and a synchronous
source/CFG record subset. Full application correctness and performance remain incomplete.

## Selected representation

Source IR already expresses record access with declared numeric field indices
(`IR_STRUCT_NEW`, `IR_STRUCT_GET`, and `IR_STRUCT_SET`). A fixed record should
therefore retain an immutable layout identity and an ordered field vector,
instead of storing declared fields in the dynamic object's string-key map.

[Go's reflection type implementation](https://go.dev/src/reflect/type.go)
separates type identity and indexed struct-field metadata. VJ adopts that
separation; this implementation uses tagged field slots rather than claiming
Go's native byte layout. [Swift's Array implementation](https://github.com/swiftlang/swift/blob/main/stdlib/public/core/Array.swift)
provides a mature example of shared storage with mutation isolation. VJ records
use the COW boundary already selected for its shared C++ aggregate store.

`ValueStore` owns immutable field descriptors. Registration returns a nonzero
store-local layout ID. Identical field lists registered twice retain distinct
identities; shape equality does not establish nominal equivalence. Execution
handles also carry the store owner and generation, so another owner's record
cannot validate merely because layout numbers coincide.

Construction receives every field, validates the complete list, copies values,
and then publishes a record handle. There is no publicly observable partially
initialized record. Reads use a numeric index and copy the field value. Writes
check the expected layout, bounds and declared field type before detaching and
replacing the field. Layout identity remains fixed after construction.

## Ownership and failure invariants

- Layout descriptors are copied; no compiler, AST or semantic pointer is kept.
- Layout IDs are scoped to their store and remain stable across store moves.
- Supported fields are canonical Bool, Int, Float64, String, nested Record,
  nullable String and nullable Record. Heap fields validate owner, generation
  and heap kind; record fields additionally validate layout identity.
- Null is accepted only for nullable fields and only with zero auxiliary and
  payload bits. A boolean payload must be zero or one.
- Batch registration accepts references to existing layouts or any new layout
  in the batch. Descriptor validation, descriptor copies, result IDs and table
  capacity are prepared before any layout is published. A rejected batch
  consumes no identities. Single-layout registration uses the same operation.
- Copying a record creates a distinct header sharing immutable backing storage.
  Mutation clones the shared field vector and copies nested aggregate headers.
  Reading a nested aggregate likewise returns a copy, so mutations require an
  explicit write back to affect the parent.
- Collection traverses record fields with the same iterative worklist as arrays.
  Only record roots and their reachable fields survive collection.
- Failed validation does not mutate the target. Failed allocation can leave
  unreachable copied headers for the next collection, but publishes no new
  record and commits no field replacement.
- Allocation does not collect inside these APIs. The execution owner must
  publish roots before explicit collection; automatic collection needs a
  separate allocation/root contract.
- The store remains single-owner and is not safe for concurrent mutation.

Field access is indexed. Creation and detachment copy a field list, so their
cost grows with field count. COW can introduce copying and handle allocation;
no throughput, startup or memory improvement is claimed without application
measurements.

## Validation and remaining integration

The maintained value-store test covers metadata ownership, distinct layout
identities, field bounds, wrong types, foreign and stale handles, nullable
validation, record and nested-record copy isolation, recursive nullable records,
GC retention from a parent root, invalid descriptors, empty records and moves.
The shared storage is built and tested under all five C++ execution flags.
Commands, outputs and source hashes are retained in
`../plan/evidence/cpp-indexed-record-storage-2026-09-30.json`.

## Checked graph binding

`CheckedAggregateLayouts` assigns runtime identities to every record node before
mapping field descriptors. It then registers the complete descriptor batch.
Nullable records and exact two-alternative Null/Record unions preserve recursive
edges without recursive expansion. Nullable strings and Null/String unions use
the corresponding string field contract. Unsupported fields reject before any
layout is installed; nullable numerics are not encoded as reference slots.

The program owner binds its owned checked type graph into its value store before
function lowering. The binding retains only node-to-layout IDs and the store
owner identity. Lookups require the matching owner; moves preserve ownership.
Identical shapes on distinct graph nodes remain distinct. Graphs without records
need no layout table allocation. Capture does not retain compiler IR pointers.

The maintained regression captures mutually recursive types, destroys their
source IR, binds layouts into a store with existing identities, constructs and
collects values, and checks owner rejection, moves, distinct shape identities,
failed-batch atomicity and unsupported nullable numeric fields. Validation for
all five builds and 40 CTest entries is recorded in
`../plan/evidence/cpp-checked-record-layout-binding-2026-09-30.json`.

Binding scans the owned graph and copies record field descriptors. It adds
compilation work; there is no measured startup improvement. Canonical identity
continues to rely on the frontend's type identities rather than structural
merging at runtime.

This does not execute source records yet. The literal frontend now emits
`IR_RECORD_INIT`, as described in `vj-cpp-record-construction-2026-09-30.md`,
after evaluating all field expressions. Other historical producer forms remain
unmigrated. CFG operations and each
backend must preserve copy semantics at assignment, call and return boundaries;
raw 64-bit handle transport alone does not do that. Array, byte, task, function
and general union fields remain unsupported by this record schema. Complete
HTTP and database applications require those boundaries and real host I/O.

Rust code and Rust FFI remain unchanged. Full-application startup and sustained
runtime metrics remain unknown.

## Shared aggregate owner update

The record-only binder has been replaced by the
[shared aggregate layout owner](vj-cpp-aggregate-layout-owner-2026-09-30.md).
Record fields can reference typed arrays; typed array elements can reference
records or arrays. Runtime descriptors use `ValueKind` and `ValueType` in one
registry with kind-checked references. Descriptor metadata preserves fixed array
extents, including zero, and array mutations enforce them. Existing record source
execution remains subject to the same validation gates. Source array execution
is still incomplete.
