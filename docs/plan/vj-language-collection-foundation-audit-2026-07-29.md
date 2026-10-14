# VJ typed collection foundation audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner task:** `VJLANG-FOUNDATION-007`  
**Status:** Complete

## Current evidence

| Surface | Current state | Consequence |
| --- | --- | --- |
| Arrays | Active VJ `[T]` and `[T; N]` types with VM/native paths | Keep as the sequence foundation |
| Tuples | Active typed values and patterns | Keep as fixed-shape product values |
| Open objects | Active `object` dynamic bags | Not a replacement for typed collections |
| `std.collections` map/set/vector | Active string-only integer handles | Useful compatibility/runtime surface, not typed `Map<K,V>` / `Set<T>` |
| `include/vj/collections.hpp` | Generic C++ `VjList`, `VjMap`, `VjSet` API exists | Not connected to VJ semantic types or the public VJ module contract |
| VM collections | Separate handle implementation in `vm_stdlib_collections.cpp` | Semantics can drift from native |
| Native collections | Separate string-only handle implementation in `vj_native_runtime.cpp` | Values and keys cannot preserve generic VJ types |
| Semantic type kinds | No `TYPE_MAP` or `TYPE_SET` | Generic collection typing is currently absent |

## Progress evidence

The semantic builtin registry now exposes `Map<K,V>` and `Set<T>` through the
existing generic-struct instantiation path. The fixture
`tests/misc/testTypedCollectionTypeSurface.vj` parses, passes semantic
analysis, and executes on the VM. This is only the type-system entrance: the
runtime value, mutation, iteration, serialization, native parity, and
product fixtures remain open.

The shared C++ collection owner now records first-insertion order for generic
`VjMap` and `VjSet`, removes stale order records on deletion, and returns keys
and values in that order. `zig build test-collections` passes 22/22 tests,
including delete-and-reinsert ordering. This does not yet replace the
string-only VM/native handle implementations.

The new `typedMap*` and `typedSet*` standard-library operations preserve VJ
values on both targets. `tests/misc/testTypedCollectionsVjValueContract.vj`
passes in the VM and as a native executable after `zig build`; it covers mixed
integer/bool values, null-on-miss, duplicate set insertion, insertion-order
arrays, updates, rejection of array keys, and explicit JSON serialization.
The same fixture stores an aggregate array in a typed map, forces repeated
allocation, and verifies that the value survives VM GC. Native storage retains
aggregate ownership through the existing dynamic-value ownership mechanism.
Native typed collection equality now compares raw aggregate handles through the
bits-aware structural comparator, restoring parity with the VM.

`tests/misc/testTypedCollectionsProductAcceptance.vj` exercises the same
contract as three finite product-shaped workloads: server request aggregation,
game inventory/state updates, and compiler-tool symbol indexing. Both fixtures
pass in VM and native executable modes. Legacy
`testCollectionsPublicContract.vj` and
`testCollectionsBinaryStringRegression.vj` continue to pass, so the new typed
surface has not changed the compatibility-only string API.

The public generic names `Map<K,V>` and `Set<T>` are semantic generic types;
the first gradual-runtime API intentionally exposes explicit integer handles
through `std.collections` rather than adding new collection literal syntax or
an implicit `any` conversion. This keeps the product surface small while the
runtime contract remains explicit. VM and native use target-specific storage
adapters because the native ABI represents legacy aggregate values as raw
handles; both adapters are covered by the same executable contract.

## Locked minimum product contract

The first collection foundation will be library-backed generic types, not new
literal syntax. This keeps the language surface small while making the types
usable by servers, games, and tools.

### Map

- Public type: `Map<K, V>`.
- Public constructor and operations are owned by a standard module; no `{K: V}`
  literal is added in this task.
- `K` must be hashable and equality-comparable. The initial key set is
  `int`, `string`, and `bool`; dynamic `any` keys require explicit narrowing.
- `V` is any valid VJ type, including structs, enums, arrays, interfaces, and
  nullable values.
- Required operations: construction, `set`, `get`, `getOrNull`, `has`,
  `remove`, `len`, `clear`, and deterministic insertion-order iteration.
- Missing lookup is represented by `V?` / an explicit found result; it must not
  use an empty string or sentinel value.
- Equality is structural over insertion-order-independent key/value pairs.
- Serialization is explicit through `std.json`; unsupported keys and values
  fail instead of silently stringifying.

### Set

- Public type: `Set<T>`.
- `T` must be hashable and equality-comparable using the same initial key/value
  domain as `Map`.
- Required operations: construction, `add`, `remove`, `has`, `len`, `clear`,
  and deterministic insertion-order iteration.
- Adding an existing value is a no-op; removing a missing value is a no-op.
- Equality is structural and order-independent.
- Serialization is explicit through `std.json` as an array; iteration order is
  preserved in the serialized array.

## Explicit non-goals for this task

- No `{K: V}` or `{T}` collection literal syntax.
- No automatic conversion between `object`, `Map`, `Set`, and `any`.
- No typeclass/HKT machinery; hashability is a bounded built-in capability
  check until a later owner task proves a better abstraction.
- No unordered iteration exposed as a product contract.
- No separate VM-only or native-only collection behavior.

## Implementation order

1. Add semantic `Map<K,V>` / `Set<T>` type representation and compatibility
   rules.
2. Add one shared value collection runtime owner used by VM and native paths.
3. Add standard-module typed operations and deterministic iteration.
4. Add positive, negative, cross-module, server, game/update-loop, compiler
   tool, VM, native, equality, hashing, and JSON fixtures.

The task remains open until all four implementation layers have executable
evidence. The existing string-handle APIs remain compatibility surfaces and do
not count as completion.
