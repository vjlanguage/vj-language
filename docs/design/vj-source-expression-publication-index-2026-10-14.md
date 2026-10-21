# Source expression publication index

Date: 2026-10-14. Status: implemented; scoped correctness gates passed.

## Evidence and owning boundary

Fresh VJ Blog source-cold attribution records 27.958 ms of dependency semantic
admission. The ordinary checked artifact performs no semantic analysis. A separate
Time Profiler recording sampled `publish_checked_body_fact` on the source path;
its exported samples and startup trace are retained in
`docs/plan/evidence/source-validation-profiler-20261014T074249Z/`.
The profiler reached listener readiness but terminated its target at its time
limit. Its 1 ms samples are diagnostic, not a correctness or latency result.

The source publisher refreshes each expression after recursive checking. It
currently searches the body's entire expression structure vector to locate the
record it already published. Repeating that search for each expression creates
quadratic work. This belongs to the semantic product data structure, not to the
scheduler, artifact reader, or runtime tier selector.

## Design comparison

Rust HIR uses an owner and a local identity to address nodes within an owner:
[Rust compiler HIR guide](https://rustc-dev-guide.rust-lang.org/hir.html).
VJ already retains body-local vector positions. Use those positions directly
through the existing expression membership table, rather than adding another
global cache or changing AST identity.

Keeping linear search requires no additional index values but repeats discovery.
Adding a second map would duplicate the existing membership owner. Instead,
replace `expression_structure_keys` with a pointer-to-position map named
`expression_structure_index`. Retain the existing vector as the record owner.

## Invariants, lifetime and failure

- One summary owns each index. Keys are borrowed source-generation identities;
  values are positions in that summary's expression structure vector.
- Reallocation cannot invalidate an index value. Never retain a pointer into the
  vector across recursive checking or insertion.
- Source validation remains single-threaded per analyzer. This change authorizes
  no parallel mutation or cross-generation reuse.
- A repeated publication updates exactly the original expression structure.
  First-visit ordering, final types, contextual conversions, captures and checked
  arguments retain their current semantics.
- Clearing or rebuilding a body clears its index. No index outlives its summary
  or source generation. No pointers are added to the artifact wire format.
- Sealing verifies cardinality, key membership, index bounds and exact
  expression-to-position agreement. Malformed maps fail closed; no linear scan
  repairs an invalid map.
- Allocation failure aborts the current compilation transaction through existing
  handling. A partially published summary must never acquire an execution
  certificate or become an artifact owner.

## Migration and acceptance

Change the summary membership container and its publisher, clearer and seal
validator together. Adapt existing fixtures and add rejection checks for wrong,
out-of-bounds and missing index entries. Run the typed-body seal regression in
the maintained component-product gate, compiler-owned module contracts,
component regression and VJ Blog product gate. The older standalone checked
type-graph fixture is updated for the schema but is not an active registered
build target; do not claim it was executed.
Then reacquire source-cold startup attribution with the same workload and compare
VJ-only phase costs across multiple rounds. Preserve historical traces and keep
Node.js ratios unknown until the complete replacement gate is eligible.

The expected complexity improvement is O(1) average expression-record lookup
instead of O(n). End-to-end improvement is unquantified until measured. The
separate body-fact reverse scan remains a visible next attribution target.

## Publication transaction refinement before the second implementation

The first five-round index-only acquisition did not show a stable improvement;
its first rounds also overlapped a regression build. Retain it as inconclusive
evidence. The same publisher still reverse-scans body facts after a duplicate
key lookup, and ordinary expression dispatch calls the completed publisher twice
without changing the expression between those calls.

Replace the analyzer-owned fact deduplication set with a key-to-vector-position
map as well. Rebuild positions whenever function rechecking compacts the fact
vector; clear them on every analyzer/module reset. Global initializer facts
have the same indexed refresh rule as function facts. Records remain owned by
the vector, and numeric positions never escape the analyzer's source generation.
Preserve both initial registration (semantic visit order) and one final refresh
(types, conversions and normalized arguments); remove only the redundant
intermediate final refresh. Contextual checking still publishes its own later
adjustments. No source check or child traversal is skipped.

These changes replace existing membership containers rather than layering a
second cache over them. Missing/incompatible records cannot select another
compiler/runtime path. Existing compilation failure handling and seal checks
continue to reject partial products. Re-run source conversion and owner contracts,
both component configurations, the full Blog gate, and VJ-only attribution after
the compiler and regression builds have finished.

This is compiler-owned core metadata. It improves backend compilation and gives
agents a verifiable identity-to-record contract, with one index value per existing
key as its complexity and storage cost. It adds no language feature or public API.

## Validation result

ReleaseFast compiler build, compiler-owned module contracts (six cases), component
owner check, source/program HTTP middleware, ReleaseFast and ReleaseSafe component
product tests, and the complete VJ Blog GA script passed. The Linux step of that
script validates the client build, not the Linux backend runtime. The historical
standalone type-graph fixture was migrated but not executed as a registered target.

A scoped C++ review found no issues; clang-tidy and cppcheck were unavailable.
Five-round VJ-only attribution showed a lower dependency-admission median
(25.657 to 24.012 ms), while listener trace changed from 53.979 to 53.382 ms,
near its observed variability. These sequential cohorts do not establish an
end-to-end speedup or Node.js acceptance. All raw values, failures and commands
are retained in the continuation checkpoint's linked evidence.
