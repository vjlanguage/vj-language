# VJ Collections and Iteration Audit

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-018.1`  
**Status:** Audit complete. Smallest missing product ops remain `VJLANG-LT-018.2`;
mutation/equality/hashing/serialization ownership remains `018.3`;
implementation without duplicate concepts remains `018.4`; product/parity
tests remain `018.5`.

## Scope

Inventory the live language and standard-library surfaces for arrays, tuples,
maps, sets, vectors, and iteration. This audit does not add APIs. It updates
the earlier `VJLANG-FOUNDATION-007` evidence
(`docs/plan/vj-language-collection-foundation-audit-2026-07-29.md`) to the
current product state for the long-term queue.

## Inventory

### Arrays (`[T]`, `[T; N]`)

| Item | State | Owner / evidence |
|---|---|---|
| Dynamic `[T]` | Language core; VM + native | Language reference; indexing + builtin `len` |
| Fixed `[T; N]` | Semantic length preserved | Language reference |
| Literals / spread | `[...]` copies array sources | Language reference |
| Equality | Recursive element equality | Language reference |
| `std.array` | `len`, `newArray`, `push`, `pop`, `getAt`, `at`, `set`, `contains`, `reverse`, `sort` | `stdlib/std/array.vj` |
| Instance methods | Not shipped (no JS-style `.push` on values) | Explicit non-goal of current surface |
| `for item in array` | Shipped | `tests/misc/testForLoopContract.vj` |
| Destructure / rest in `for-in` | Shipped | same fixture |

Arrays remain the canonical sequence foundation. String-handle `vec*` in
`std.collections` is a parallel compatibility path, not a second sequence type
for new product code.

### Tuples

| Item | State | Owner / evidence |
|---|---|---|
| Literals `(a,)`, `(a, b)`, `()` | Language core | Language reference |
| Patterns / `for (a, b) in …` | Shipped | `testForLoopContract.vj` |
| Module / algorithms | No `std.tuple` product module | Gap for `018.2` only if product needs helpers |

Tuples are fixed-shape product values, not growable collections.

### Maps

| Surface | State | Notes |
|---|---|---|
| Semantic `Map<K,V>` | Type entrance exists | `testTypedCollectionTypeSurface.vj` |
| Runtime `typedMap*` | Value-preserving int handles | `stdlib/std/collections.vj`; `testTypedCollectionsVjValueContract.vj` |
| Ops today | `New/Set/Get/Has/Remove/Size/Keys/Values/Entries/Clear/Free/Equal` | Insertion-order keys/values/entries |
| Missing lookup | `null` (not `""`) | Typed path; string `mapGet` still uses `""` |
| Key domain | Hashable scalars; array keys rejected | Fixture covers rejection |
| String `map*` | Compatibility string→string handles | JSON-string keys/values helpers |
| Instance methods on `Map` values | Not shipped | Handle API only |
| `for (k, v) in map` | **Not** a language product path today | Iterate `typedMapEntries` / keys arrays instead |
| `{K: V}` literal | Rejected (FOUNDATION-007) | Still rejected |

### Sets

| Surface | State | Notes |
|---|---|---|
| Semantic `Set<T>` | Type entrance exists | Same type-surface fixture |
| Runtime `typedSet*` | Value-preserving int handles | `Add/Has/Remove/Size/Values/Clear/Free/Equal` |
| String `set*` | Compatibility | JSON-string values listing |
| `for x in set` | **Not** direct; use `typedSetValues` | Same as maps |
| `{T}` literal | Rejected | Still rejected |

### Vectors (string handles)

| Surface | State | Notes |
|---|---|---|
| `vec*` in `std.collections` | String-only dynamic array handle | Compatibility; prefer `[T]` + `std.array` for new code |
| Capacity / contains | Present | `vecCapacity`, `vecContains` |

### Iteration (language)

| Form | Supports | Does not support (today) |
|---|---|---|
| C-style `for (; ;)` | Index loops | n/a |
| `for x in expr` | Arrays, strings, ranges (fixture), nested patterns | Direct Map/Set/typed-handle iteration |
| `while` / `break` / `continue` | Shipped | n/a |
| Iterator protocol / `next()` | **Absent** as public product | Not invent for 018.1 |

## Layering (honest)

```
Language core:  [T] / [T;N] / tuples / for-in / patterns
      ↓
std.array:      typed sequence helpers on [T]
      ↓
std.collections typedMap*/typedSet*:  gradual Map/Set runtime (int handles)
      ↓
std.collections map*/set*/vec*:       string-handle compatibility only
      ↓
include/vj/collections.hpp VjList/Map/Set: C++ owner; order semantics shared;
                                         not a second VJ module API
```

Duplicate concepts to avoid in `018.4`: growing a third public vector type,
teaching `object` as Map, or exposing string-handle `map*` as the typed
product path.

## Gaps deferred (not fixed here)

1. **018.2** — smallest missing product ops (likely: direct Map/Set for-in or
   stable entry iterator helpers, `getOr`/`getOrNull` naming vs bare `null`,
   typed vector if still needed beyond `[T]`).
2. **018.3** — single ownership doc for mutation, equality, hashing,
   JSON serialization across typed vs string handles.
3. **018.4** — collapse duplicate runtimes without shims; keep one semantics.
4. **018.5** — expand server/game/tool/negative/parity beyond existing
   typed-collection fixtures.

## Explicit non-goals retained

- No new collection literal syntax in this audit.
- No automatic `object` ↔ `Map` / `Set` conversion.
- No claiming Iterator/HKT machinery as shipped.
- No marking string-handle APIs as the typed product completion path.

## Verification

`scripts/checks/language/check_vj_collections_iteration_audit.py` verifies inventory tables,
surface file anchors, and deferred-owner links.
