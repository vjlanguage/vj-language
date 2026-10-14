# VJ Collections — Mutation, Equality, Ordering, Hashing, Serialization

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-018.3`  
**Status:** Contract defined for the typed product path (`typedMap*` /
`typedSet*` + language arrays/tuples). Implementation without duplicate
concepts remains `VJLANG-LT-018.4`. Product/parity tests remain `018.5`.

**Lifecycle status correction (2026-09-25):** This document remains evidence
for the historical mutation, ordering, equality, hashing, and serialization
semantics, but its integer-handle ownership and explicit-free assumptions are
superseded as the target architecture. Source re-audit found process-global
typed collection slots with no VM owner or VM-destroy cleanup. The canonical
target is first-class VM-managed `Map<K,V>` / `Set<T>` values; do not treat the
integer handle lifecycle below as a current safe cross-VM contract. Preserve
the behavior that remains valid during migration, and resolve API details in
the [runtime value-boundary redesign](../design/vj-runtime-value-boundary-redesign-2026-09-25.md#typed-collection-stale-value-path).
No implementation or regression test has yet closed this migration.

## Scope

Lock one semantics model for mutation, equality, ordering, hashing, and
serialization on the typed collection surface identified in `018.1`/`018.2`.
String-handle `map*`/`set*`/`vec*` stay compatibility-only and must not redefine
these rules. Language `[T]` / tuple rules stay as in the language reference;
this document owns Map/Set handle semantics and how they meet arrays/JSON.

## Surfaces in scope

| Surface | Role |
|---|---|
| `typedMap*` / `typedSet*` | Product Map/Set runtime (int handles) |
| Language `[T]` / tuples | Sequences and entry pairs `[[k,v],…]` |
| `std.json.stringifyValue` | Explicit serialization only |
| String `map*`/`set*`/`vec*` | Out of product semantics (compat) |

## Mutation

1. **Map set:** `typedMapSet(id, key, value)` inserts or replaces. Replacing an
   existing key updates the value and **does not** change that key’s position in
   insertion order. Returns `false` only when the handle is invalid or the key
   is unsupported; successful insert/replace returns `true`.
2. **Map remove:** deletes the key and removes it from insertion order. Missing
   key → `false` (no-op failure, not throw).
3. **Map clear / free:** `clear` empties contents and order; `free` releases the
   handle slot. Use-after-free returns fail-closed defaults (`false` / `null` /
   `0` / empty arrays).
4. **Set add:** inserts if absent; duplicate → `false` (no-op). Unsupported
   value → `false`.
5. **Set remove / clear / free:** same fail-closed pattern as Map.
6. **Aliasing:** stored values retain reference semantics for aggregates (arrays
   / objects) per existing typed-collection GC fixture; mutation of a retained
   array value is visible through later `Get`.
7. **Snapshot iteration:** `Keys` / `Values` / `Entries` / `SetValues` return
   new arrays. Mutating the map/set during a `for` over those arrays does not
   live-update the snapshot (`018.2` M4).
8. **M1 presence:** until `TryGet` ships, products that store `null` values
   **must** use `typedMapHas` before interpreting `typedMapGet == null` as a
   stored null. `018.4` must implement `typedMapTryGet` (preferred) or an
   equivalent found/payload split; `Get` alone must not remain the only lookup.

## Equality

1. **Map equality (`typedMapEqual`):** same entry count; for every key in the
   left map, right has that key and `vj_value_equal` holds on values. Order does
   **not** affect equality (fixture: ignore insertion order).
2. **Set equality (`typedSetEqual`):** same size; every element of left is in
   right (order-independent).
3. **Array / tuple equality:** recursive element equality (language reference);
   entry pairs compare as arrays of length 2.
4. **Handle identity:** two different handle ids may still be equal by content.
5. **Null values:** a key present with value `null` equals another map with the
   same key→null; absence of the key is not equal to present-null (requires M1
   for product-safe construction of such maps).

## Ordering

1. **Canonical order:** first-insertion order of keys (Map) or values (Set).
2. **Delete then reinsert:** key/value is appended as a **new** last insertion
   (shared C++ owner behavior; covered by `test-collections`).
3. **Replace in place:** does not reorder.
4. **Product iteration order:** `Keys` / `Values` / `Entries` / `SetValues`
   must match insertion order. Equality must not require matching order.
5. **No unordered product contract:** bucket order must never be exposed as the
   public walk.

## Hashing

1. **Allowed Map keys / Set elements (product):** `int`, `bool`, `string` only
   (`typed_collection_key_is_supported`). Arrays, maps, sets, objects, and other
   aggregates are rejected (`Set`/`Map` return `false`).
2. **Hash function owner:** `vj_value_hash` for typed storage:
   - `null` → `0` (not a product key)
   - `bool` → `0`/`1`
   - `int` / `float` bits / string content hash
   - other objects → pointer hash (not admitted as product keys)
3. **Equality for hashing:** collide resolution uses `vj_value_equal` on keys.
4. **Floats as keys:** not in the product key domain even if the C hasher
   accepts doubles — do not document float keys as supported.
5. **No public `hash(value)` stdlib export** required in this wave; hashing is
   an implementation capability behind typed collections.

## Serialization

1. **Explicit only:** use `std.json.stringifyValue` / parse helpers on arrays
   produced by `Entries` / `Values` (or application-built structures). No
   implicit Map/Set JSON wire type.
2. **Map wire shape:** JSON array of pairs  
   `[[key, value], …]` in insertion order (matches `typedMapEntries`).
3. **Set wire shape:** JSON array of values in insertion order
   (`typedSetValues`).
4. **Unsupported / non-JSON values:** fail or omit per `std.json` rules; do not
   silently coerce via string-handle `mapKeys` JSON strings.
5. **Round-trip:** deserialize into arrays/objects first, then rebuild with
   `typedMapSet` / `typedSetAdd`. No hidden revive of handle ids across process.
6. **Null values in JSON:** a present null serializes as JSON `null` inside a
   pair; absent keys are simply omitted from `Entries`.

## Arrays and tuples (cross-reference)

- Arrays mutate through indexing / `std.array` helpers; they are not Map/Set.
- Tuple literals are immutable product values at the language level; entry pairs
  from `Entries` are ordinary `[any]` arrays of length 2, not tuple types,
  unless the product wraps them.

## Rejected alternatives

1. Defining product semantics on string-handle `map*`/`set*`/`vec*`.
2. Order-sensitive Map/Set equality.
3. Pointer-identity equality for string/int keys.
4. Auto JSON of a bare handle id.
5. Admitting array/object keys via pointer hash as a supported product feature.

## Relationship to adjacent owners

- Missing ops M1–M4: `VJLANG-LT-018.2`
- Implement without duplicate VM/native concepts: `VJLANG-LT-018.4`
- Expanded fixtures: `VJLANG-LT-018.5`

## Verification

`scripts/checks/language/check_vj_collections_semantics_contract.py` verifies mutation,
equality, ordering, hashing domain, serialization shapes, and rejections.
