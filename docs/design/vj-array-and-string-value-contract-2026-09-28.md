# VJ Array and String Value Contract

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Initial Unicode-aware string API, copy-on-write append, and indexed replacement implemented in the replacement runtime; broader array and string APIs remain pending
Scope: Array storage, mutation, string encoding, indexing units, and standard-library migration

## Why this boundary is next

Before the array mutation slice, the replacement engine represented arrays as
immutable shared `Arc<[RuntimeValue]>` values. It now uses copy-on-write
`Arc<Vec<RuntimeValue>>` storage for explicit append, while the `Array<T>` loop
contract and broader array operations remain incomplete. The replacement
`std.array` module is intentionally unnecessary for the selected source
closure: array length, indexing, append, and indexed replacement are language
operations. The initial `std.string` module is implemented with explicit
UTF-8 byte and Unicode scalar operations. A fresh ordinary VJBlog invocation
now advances through array and string imports, then stops at other absent
standard-library modules. The legacy modules expose mutable
array intrinsics and string operations whose contracts do not fit the
replacement value model. Copying their intrinsic names would preserve the old
ownership rules instead of resolving this boundary.

## Decisions

### Arrays

1. `Array<T>` is a value type. Assignment, argument passing, closure capture,
   and task suspension preserve a snapshot: mutating one value cannot change
   another value that shares its prior storage.
2. Array storage is a growable contiguous vector with shared ownership and
   copy-on-write mutation. The Rust representation candidate is
   `Arc<Vec<RuntimeValue>>`; capacity belongs to the shared storage, not to
   each language value.
3. Read-only copies are O(1). Index reads are O(1). An append to uniquely
   owned storage is amortized O(1); mutation of shared storage first copies
   the elements, then mutates the detached vector. The runtime must preserve
   this complexity contract without exposing capacity as a correctness
   guarantee.
4. Mutation is explicit in source semantics. A mutating array operation must
   target a mutable binding. The checker and lowering must identify that
   target so the interpreter can replace its value after a copy-on-write
   detach. Mutating operations cannot suspend while holding an internal
   storage borrow. Ordinary immutable aliases remain valid snapshots.
5. Array literals allocate their final known length once. `append`, `pop`, and
   indexed replacement use the same storage owner and mutation semantics;
   there is no second legacy array owner or benchmark-only vector path.
6. Out-of-range reads and writes fail with a stable bounds error. Empty arrays
   are ordinary zero-length values. Element order is stable. Generic
   `sort`, hashing, and equality beyond currently supported comparable types
   require separately specified comparator/type constraints and are not
   silently supplied by the runtime.

### Strings

1. `string` is immutable valid UTF-8 backed by shared storage. Concatenation
   produces a valid string; it never exposes an unvalidated byte buffer.
2. String operations name their unit. `byteLength` and `sliceBytes` use UTF-8
   byte offsets; slicing succeeds only at UTF-8 boundaries. `scalarLength` and
   scalar iteration operate on Unicode scalar values and are O(n). Grapheme
   cluster segmentation is a separate Unicode-aware operation, not the
   implicit meaning of every integer index.
3. Strings are not integer-indexed. This avoids choosing an implicit byte,
   Unicode scalar, UTF-16 code-unit, or grapheme interpretation for `s[i]`.
   Byte slicing has an explicit name and returns a checked failure for invalid
   boundaries.
4. Equality and ordering compare the exact UTF-8 scalar sequence. They do not
   normalize text or consult locale. Unicode normalization, case folding, and
   locale-sensitive behavior remain explicit operations with explicit costs.
5. Search and split results use byte offsets and boundaries. A future
   grapheme-aware text API may expose opaque string indices, but it must not
   change the meaning or complexity of byte-oriented operations.

## Mature implementation comparison

- Go slices separate a view's length and capacity from the backing array.
  `append` returns the possibly reallocated slice, and growth is amortized
  rather than copying for each insertion. VJ adopts contiguous storage,
  explicit returned values, and spare capacity; it does not adopt Go's
  observable shared-backing-array mutation because that conflicts with VJ's
  selected value semantics. See the Go team's [slice mechanics](https://go.dev/blog/slices)
  and [slice usage and internals](https://go.dev/blog/slices-intro).
- Rust `Vec<T>` provides contiguous growable storage, O(1) indexing, and
  amortized O(1) push under unique mutable ownership. Rust `String` is valid
  UTF-8, reports byte length in O(1), and intentionally does not support
  integer indexing because a character has variable byte width. VJ adopts
  these representation and complexity properties while its runtime uses
  shared ownership. See [`Vec`](https://doc.rust-lang.org/std/vec/struct.Vec.html)
  and [`String`](https://doc.rust-lang.org/std/string/struct.String.html).
- Swift `Array` has value semantics and copy-on-write storage: copies share
  storage until mutation, then a mutating owner detaches if storage is shared.
  VJ adopts this alias behavior and uses mutation points visible to static
  checking. Swift `String` indexes extended grapheme clusters and compares
  canonically equivalent Unicode representations. VJ deliberately keeps
  grapheme indexing and canonical normalization explicit because they require
  traversal and Unicode policy decisions that should not be hidden in every
  string operation. See [Swift Array copy-on-write](https://developer.apple.com/documentation/swift/array)
  and [Swift String](https://developer.apple.com/documentation/swift/string).

These mechanisms solve different ownership problems. Rust's amortized growth
assumes unique mutable access; Go exposes aliasing through slices; Swift
preserves value semantics by paying for a detach only when storage is shared.
VJ combines a single interpreter owner, explicit mutable bindings, and
copy-on-write storage. The expected cost is reference-count traffic and an
O(n) copy on the first mutation after a value has been shared. Profiles must
measure whether that cost is acceptable on the fixed VJBlog workload.

## Required compiler and runtime changes

- The type checker must reject mutation through an immutable binding and
  resolve array operation result/element types before CFG construction.
- Typed HIR/CFG must represent mutation of the resolved local binding
  explicitly. It cannot encode mutation as a call to an arbitrary user
  function whose effects are unknown.
- The interpreter must detach shared storage before mutation, retain capacity
  on unique storage, and update the target binding only after a successful
  bounds/type check. Failed operations leave the prior value unchanged.
- Async suspension may retain arrays but cannot retain a mutable-storage
  borrow. Mutation runs as a non-suspending operation on the interpreter
  owner.
- Root visitation must traverse every array element after storage changes.
  Old snapshots remain valid roots until their owning values become
  unreachable.
- UTF-8 byte slicing must reject negative, reversed, out-of-range, or
  non-boundary offsets without panicking. Scalar iteration must be correct for
  multi-byte UTF-8 and empty strings.
- The replacement standard-library API should use these operations. Legacy
  `_array_*` and `_string_*` intrinsic families are behavioral evidence only;
  they are not ABI requirements and must not be ported wholesale.

## Migration and validation sequence

1. Record a source-level usage inventory for array and string operations in the
   VJBlog request closure. Classify each use as required, replaceable with a
   language expression, or outside the first workload.
2. Implement checker and CFG support for explicit array mutation and test
   mutable versus immutable bindings, aliases, nested values, bounds errors,
   closures, and mutation before/after `await`.
3. Replace the runtime array storage owner with shared growable storage. Test
   snapshot isolation, unique append capacity reuse, detach-on-write, ordered
   traversal, and collector roots. Include allocation/copy counters in
   diagnostics, not as benchmark shortcuts.
4. Implement named UTF-8 byte and scalar operations with boundary and Unicode
   tests. Add normalization only as an explicit operation.
5. Migrate the selected VJBlog route graph to the replacement APIs; remove old
   array/string owners from that graph after equivalence passes.
6. Run the ordinary `vj run` VJBlog correctness oracle and the fixed cold and
   validated-artifact Node comparisons. Report source bytes/elements processed,
   allocation and copy counts as diagnostics, and all required timing,
   CPU, latency, throughput, and memory metrics. This design itself carries no
   performance result.

## Acceptance invariants

- Mutating one copied array cannot change any other array value.
- Unique append is amortized O(1); shared append pays at most one detach copy
  before subsequent unique mutations reuse capacity.
- Read, write, append, pop, and array iteration preserve element type and
  order; failures do not partially mutate the previous value.
- String byte offsets are never confused with scalar or grapheme positions.
- All string values remain valid UTF-8 and comparisons are deterministic and
  locale independent.
- Ordinary `vj run` behavior and source/artifact paths remain semantically
  identical. No cache or prepared-path benchmark substitutes for the product
  path.

## Initial replacement implementation

The replacement engine now provides `std.string` over `intrinsic.string`.
The API exposes byte length separately from Unicode scalar length; `len`,
`substring`, and `indexOf` use Unicode scalar positions. Byte-oriented work
uses the explicitly named `byteLen`. Slicing uses a half-open range and
reports invalid or out-of-bounds ranges as runtime errors. Trimming follows
Unicode whitespace; case conversion uses Unicode mappings; split rejects an
empty delimiter. These rules are implemented in the replacement product
runtime rather than copied from the legacy intrinsic family.

Ordinary CLI process tests cover a multi-byte string containing both a
two-byte and a four-byte UTF-8 scalar, byte/scalar lengths, scalar search,
scalar slicing, and out-of-range failure. This slice makes `std.string`
available to the replacement source resolver. It does not make VJBlog
executable: the ordinary-run diagnostic still reports 11 absent standard
library modules. Performance remains unmeasured.

The replacement interpreter stores arrays as `Arc<Vec<RuntimeValue>>`.
Source code can query an array's read-only `length`, append with
`mutableArray.append(value)`, and replace an element with
`mutableArray[index] = value`. The body checker resolves the receiver binding,
requires it to be mutable, checks the element type, and requires an integer
index. Typed HIR and CFG carry dedicated append and indexed-set operations;
the interpreter uses `Arc::make_mut` to retain capacity when storage is unique
or detach when a snapshot shares it. Captured mutable locals update the same
managed cell. Neither operation retains a borrow across suspension. Indexed
writes validate bounds and type before changing the target value.

Ordinary CLI process tests exercise cold and cached artifact runs, alias
snapshot isolation, immutable-binding rejection before execution, mutation
through a shared closure cell, and appending while a `for-in` loop iterates its
original snapshot. Indexed-write tests cover cold source, a validated
artifact, copy-on-write aliases, captured mutable cells, immutable bindings,
type mismatch, and out-of-bounds failure. These tests establish behavior, not
amortized allocation cost or performance. The selected Express and VJBlog
source closure has migrated its direct free-function array operations to the
replacement language surface and removed its `std.array` imports. The ordinary
CLI parser accepts the migrated source; whole-graph semantic checking and
broader application integration remain outstanding because other replacement
standard-library modules are absent.
