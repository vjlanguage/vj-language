# Immutable aggregate candidate

## Decision before implementation

Investigate immutable aggregate identities as the alternative left open by the
ownership-reset proposal. This is a C++ production candidate, not accepted
performance evidence. No Rust/Cargo input or alternate execution selector is
introduced. Existing independent value semantics, complete static checking,
canonical Place storage and failure behavior remain required.

The mutable-wrapper census measured 2,255,365 logical entries from reads/copies
in one qualified 10,000-response process. It does not quantify removable CPU.
Source audit finds four modifying ValueStore interfaces: record_set, array_set,
array_append and object_set. The ordinary product reaches them through record
and array primitives; other current callers are tests. Construction and native
resource attachment happen before the newly constructed value escapes. This
boundary permits eliminating published mutable aggregate entries together.

## Alternatives

Swift-style ownership and COW require explicit owned edges and a uniqueness
proof spanning mutation. Existing machine slots and GC reachability views cannot
supply that proof. [Swift ownership SIL](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md).

Immutable collections support new versions through structural sharing, as
described by [Clojure data structures](https://clojure.org/reference/data_structures).
For VJ this avoids language-edge reference counts: tracing still owns lifetimes,
and a copied handle always denotes unchanged data. Source variables remain
mutable through Place writeback. This is an implementation inference, not an
adoption of Clojure's language semantics or a claim to its complete algorithms.

A flat array copied on every write is rejected: repeated append would become
quadratic. The candidate uses a 32-way persistent indexed tree, sharing unchanged
nodes and cloning only the modified path. Internal shared_ptr counts protect tree
nodes; they are not language-value ownership counts. Small leaves grow up to 32
elements. Fixed record fields and dynamic object maps initially copy their flat
containers on update; large record/object write cost remains an explicit risk.

## Runtime and compiler contract

- Published Array/Object/Record data is immutable. Ordinary copy/get validates
  the existing value and returns its identity, without creating a wrapper.
- ValueStore setters receive a mutable value slot by reference. They validate
  layout/index/value, prepare a separate new container/version, allocate its
  handle, then replace that slot. Failure leaves the slot and prior values
  unchanged. No existing published entry is modified.
- Record/Array Write and Array Append primitives return Handle, replacing their
  old Void ABI result. The checked producer consumes each returned child/root
  and commits it through the existing Place owner. Source append still returns
  void; assignment still returns its original RHS.
- Admission rejects old Void write/append shapes across all execution tiers.
  Bump the native execution-context ABI version and require the new operation
  result shape at checked CFG admission. The raw CFG program view has no version
  field. Do not retain an old in-place ABI adapter.
- Retire aggregate mutation in the historical generic-IR lowering interface:
  that representation does not carry canonical Place storage. Reject those
  operations explicitly. Ordinary source compilation uses checked source CFG
  and its Place owner; this change does not preserve the historical IR mutation
  API through an adapter.
- Native capability records stay immutable and share the same capability owner.
  Arrays/records retain child handle edges; optional/variant and host boundaries
  remain traced. Existing closure/cell/task cycles continue to use their existing
  collectors. No acyclic assumption replaces cycle handling.
- Primitive helpers neither collect nor call/suspend. Prepare new versions
  before publication and keep numeric indices rooted/spilled through RHS await.
  Borrow admission remains conservative. Immutable sharing is not permission to
  skip root publication, arena/generation validation or checked ABI admission.

## Persistent array invariants

Each ArrayData has a size, depth and root. A depth-zero root is a leaf of at most
32 values; other nodes hold at most 32 ordered children. Index traversal consumes
five index bits per level. Append grows a root at capacity and writes only the
new path. A private mutation of a uniquely held internal node is permitted only
while constructing a new version under the single-owner heap. Shared nodes are
copied first; no mutable node reference is exposed to callers. Root sharing across
different immutable ArrayData versions therefore preserves all older values.

Bounds, fixed lengths, selected layouts and new values validate before mutation.
Allocation and length failure destroy the unpublished version. The final slot
replacement occurs only after handle allocation succeeds. Logical heap entries
and native persistent-tree allocations are distinct quantities.

## Acceptance and adoption

First qualify handle-sharing copies, deep arrays across tree height boundaries,
retained snapshots, nested Place writes, aliases, globals/cells, await, native
capabilities, stale/foreign handles, failures and tracing. Update tests for the
new returned-handle ABI; old in-place assumptions must fail admission. Run
component/sanitizer and ordinary-source checks for all five flags serially.

Then compare ordinary applications against retained old products and Node, with
diagnostics disabled. Repeat the allocation census separately. Include a genuine
mutation-heavy equivalent application; correctness fixtures and allocation counts
are not performance evidence. Record startup, throughput, CPU, p95 and memory
with absolute values and uncertainty. Persistent nodes can increase memory and
tracing cost. Without broad write/lifecycle evidence, this remains a candidate;
do not declare the ownership reset or goal complete.
