# VJ Collections — Smallest Missing Product Operations

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-018.2`  
**Status:** Identified. Mutation/equality/hashing/serialization ownership remains
`VJLANG-LT-018.3`. Implementation without duplicate concepts remains
`VJLANG-LT-018.4`. Expanded product/parity tests remain `VJLANG-LT-018.5`.

## Inputs

- Audit: `docs/plan/vj-language-collections-iteration-audit-2026-07-30.md`
  (`VJLANG-LT-018.1`)
- Minimum contract: `docs/plan/vj-language-collection-foundation-audit-2026-07-29.md`
  (`VJLANG-FOUNDATION-007`)
- Live surface: `stdlib/std/collections.vj` typedMap*/typedSet* + `std.array`

## Already sufficient (do not reinvent)

| Need | Current answer |
|---|---|
| Sequences | `[T]` + `std.array` (`push`/`pop`/`getAt`/…) |
| Fixed products | Language tuples |
| Map CRUD + size | `typedMapNew/Set/Get/Has/Remove/Size/Clear/Free` |
| Set CRUD + size | `typedSetNew/Add/Has/Remove/Size/Clear/Free` |
| Insertion-order walk | `typedMapKeys/Values/Entries`, `typedSetValues` |
| Entry iteration | `for [k, v] in typedMapEntries(id)` over `[[k,v],…]` |
| Set iteration | `for v in typedSetValues(id)` |
| Equality | `typedMapEqual` / `typedSetEqual` |
| Explicit JSON | `json.stringifyValue` on entries/values arrays |
| String-handle map/set/vec | Compatibility only — not the typed product path |

## Smallest missing set (ordered)

These are the only gaps that block the FOUNDATION-007 product contract without
expanding language syntax or adding a third vector type.

### M1 — Missing-key vs stored-null distinction (Map)

**Gap:** `typedMapGet` returns `null` both when the key is absent and when the
stored value is `null`. Products that store nullable values cannot use Get alone.

**Required product ops (choose one primary; do not ship both styles):**

1. Prefer: `typedMapGetOrNull(id, key) -> any` documented as “present value or
   null”, **plus** mandatory `typedMapHas` before treating null as a value; or
2. Better root form: `typedMapTryGet(id, key) -> [found, value]` (boolean
   found plus payload). Tuple return types `(bool, any)` are not yet parseable
   in the grammar, so the array pair is the shipped product form.

Empty-string miss sentinels remain forbidden (string `mapGet` debt stays
compatibility-only).

**Owner for semantics detail:** `018.3`. **Owner for implementation:** `018.4`.

### M2 — Defaulting lookup (Map)

**Gap:** No `getOr` for counters, caches, and config bags.

**Required:** `typedMapGetOr(id, key, defaultValue) -> any` that returns the
stored value when `has`, else `defaultValue` (does not insert).

Depends on a correct presence check (`Has` or M1). Thin; no new type.

### M3 — Length naming convergence

**Gap:** Product contract says `len`; public API says `typedMapSize` /
`typedSetSize`. Builtin `len` applies to arrays/strings, not typed handles.

**Required:** Public `typedMapLen` / `typedSetLen` as the canonical names
(aliases of Size), or rename Size → Len in one breaking cleanup under `018.4`
with docs/tests updated together. Do not keep three synonyms.

### M4 — Documented product iteration recipe (no new syntax)

**Gap:** Language `for x in mapHandle` is not supported; products may assume it.

**Required (docs + fixture only, not new grammar):** lock the recipe

- Map: `for entry in collections.typedMapEntries(id) { let pair = entry as [any]; … }`
- Set: `for value in collections.typedSetValues(id) { … }`

Entries remain insertion-ordered `[[k,v],…]` snapshots (mutation during the
loop does not live-update the snapshot). Direct Map/Set for-in syntax stays
**out of scope** for this smallest set.

**Product proof (`VJLANG-CWAVE-003`):** library recipe is sufficient for server /
game / compiler-tool workloads — see
`tests/misc/testStdTypedForInLibraryProof.vj` and
`scripts/checks/language/stdlib/check_vj_std_typed_for_in_library.sh`. typedVec and Map/Set for-in
syntax remain proposal-gated; no syntax was added.

## Explicitly not in the smallest set

| Candidate | Why deferred |
|---|---|
| `typedVec*` / third vector type | `[T]` + `std.array` is the sequence foundation |
| Language `for` over Map/Set handles | Entries/values + for-in already product-complete |
| Iterator/`next()` protocol | Larger than needed; reopen only with product repro |
| `{K:V}` / `{T}` literals | Rejected by FOUNDATION-007 |
| Instance methods on Map values | Handle API remains until a later owner task |
| Array `map`/`filter`/`slice` stdlib wave | Separate algorithms pass; not Map/Set blockers |
| `isEmpty` helpers | Expressible as `Len == 0`; optional later sugar |
| Tuple utility module | No product gap from 018.1 |

## Acceptance for later implementors

`018.4` is not complete for collections until M1–M3 exist on VM and native with
fixtures, and M4 is stated in language reference / std.collections docs with a
focused for-in-over-entries test. `018.3` must define how M1 interacts with
equality, hashing, and JSON when values are null.

## Verification

`scripts/checks/language/check_vj_collections_missing_ops.py` verifies M1–M4, rejected
candidates, and owner links.
