# Atomic continuation catalog lookup

Status: experiment rejected; no core application benefit demonstrated. Exact source
restoration passed. See [full results](vj-cpp-catalog-publication-batch-results-2026-10-03.md).

## Confirmed boundary and budget

The sealed admission-state generation retains five non-scoring ordinary AOT startup
observations. The first observation has 455 functions, 19,469 checked instructions,
325,560 emitted machine instructions and 1,430,864 object bytes. Its catalog costs
25.274 ms: native emission 13.739250 ms, object generation 4.482041 ms and combined
object admission/symbol lookup 5.721875 ms. These are component wall intervals,
not whole-application CPU shares or the cause of the retained 149.213291 ms outlier.

The current catalog performs one LLJIT lookup per function. Each request enters
ORC's blocking lookup protocol. The first request also materializes the object;
the remaining request overhead has not been isolated. The entire combined phase
is only an upper bound on possible benefit. Do not credit its full duration to
repeated queries or predict an application speedup from a request count.

## Mature mechanism and decision

[LLVM ORC](https://llvm.org/docs/ORCv2.html) accepts a set of required symbols in
one ExecutionSession lookup. Its
[LLJIT implementation](https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-18.1.8/llvm/lib/ExecutionEngine/Orc/LLJIT.cpp)
uses the main JITDylib with MatchAllSymbols and Ready resolution.
Use that same search order, target mangling and required readiness for one catalog
request. Reconstruct entries in source order from the returned symbol map.
Do not use unordered result iteration as declaration order.

## Ownership, failure and concurrency

The caller remains serialized. Checked bodies and emission are unchanged. One
resource tracker owns the complete object. No entry is published until every
required symbol is Ready, present and non-null. Any object/lookup/order validation
failure rolls the whole tracker back. Previously committed catalogs retain their
entries. Catalog storage lives until compiler destruction after runtime cleanup.
Single-function demand compilation uses the same catalog owner and contract.
No new runtime selector, preparation path, cache or Rust code is introduced.

## Acceptance and rejection

Cover multi-entry ordering, repeated source pointers, synchronous/asynchronous
entries, failed catalog rollback and prior-entry survival with native component
checks. Build each of the five existing product flags separately, then repeat all
175 ordinary-source gates before acquisition. Freeze source, products, comparator,
fixtures and driver identities. Acquire serialized alternating old/new ordinary
source applications, preserving all failed rounds, then fresh Node comparisons
where justified. Cold source disables artifact caching; OS caches are disclosed.
Component traces are diagnostic only. A small or unproved application gain must
not be presented as solving the AOT outlier or the main startup architecture.
