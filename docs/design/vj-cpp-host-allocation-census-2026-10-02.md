# C++ Host Allocation Census

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented diagnostic, qualified application counts,
and replacement investigation. No runtime speedup is claimed.

## Question and measurement boundary

The previous execution census found repeated routing work and generic aggregate
accesses. This census measures the common product host boundary used by both
interpreted and generated native callers. Each operation records calls and the
monotonic `ValueStore::allocation_count` difference across the synchronous call.
Counters retain full 32-bit module and ordinal identities.

These are ValueStore allocation events, not bytes, all C++ allocator events,
live heap size, CPU time, or GC time. Failed calls are included. Synchronous
nested calls would be inclusive and non-additive; asynchronous completion after
return is excluded. Compiler and scheduler allocations outside this boundary
are also excluded. Neither these counts nor the earlier instruction counts
quantify the fraction of the Node performance gap.

The sink is enabled only with `VJ_CPP_EXECUTION_CENSUS_FILE` and appends to its
`.host.jsonl` companion. One process/runtime exclusively owns each sink. RAII
covers early returns; diagnostic allocation failure or counter saturation marks
the footer incomplete. Consumers require a complete footer and no output-error
diagnostic, because a flush/close failure can occur after writing the footer.
Disabled diagnostics do not query allocation counters or allocate map entries.

## Qualified workload

Typed-slot and AOT each ran 19,000, 38,000, and 19,000 ordinary source-path
requests, with concurrency 16 over the fixed 19 public reads. All 152,000
responses qualified status, bodies, and headers; all children exited normally.
All six execution and host dumps passed admission. Frozen source identities and
six retained product binaries matched after measurements.

Incremental counts subtract the mean of the short runs from the long run and
divide by 19,000. Both short runs have identical host counts and allocation
counts, and the complete host deltas are identical between typed-slot and AOT.
This removes fixed startup/probe counts from the estimate; it does not subtract
startup CPU or replace the uninstrumented benchmark contract.

## Results

| Host operation | Calls per request | Attributed allocation events per request |
| --- | ---: | ---: |
| Record construction | 25.1053 | 28.1053 |
| Record read | 255.2632 | 154.5789 |
| Record copy | 105.4211 | 105.4211 |
| Array construction | 8.2632 | 22.2105 |
| Array read | 99.7895 | 49.8421 |
| Array copy | 45.6842 | 45.6842 |
| Array length | 116.7895 | 0 |
| Array append | 9.5263 | 8.1579 |
| All host operations | 852 | 460.4737 |

Record/array reads and explicit copies attribute 355.5263 allocation events per
request. This identifies a substantial, backend-independent allocation source.
It does not establish its CPU cost or prove that every copy can be eliminated.

The source explains the result: copying an aggregate creates a fresh heap
handle entry sharing its COW backing. Aggregate reads can copy their result;
parameter and local value semantics introduce additional explicit copies.
Compiling the same operations with AOT leaves this work unchanged. Generating
more native code therefore cannot by itself solve this allocation mechanism.

## Correctness checks and review

Both guarded ReleaseFast products build. A small ordinary source fixture checks
exact diagnostic accounting: one record construction allocates one entry, one
record local copy allocates one entry, and one scalar field read allocates none.
Both strategies pass. An initial harness incorrectly assumed the program's
integer return was the CLI process exit code and omitted local-copy accounting;
the assertions were corrected to the actual command and compiler contract.
This was a harness correction, not a language implementation change.

Scoped read-only C++ review found no lifetime, identity-width, exception-safety,
or overflow blocker. The common host boundary and diagnostic ownership were
reviewed; this is not full runtime or sanitizer acceptance. Only the two
diagnostic strategies were rebuilt here. Five-strategy uninstrumented acceptance
is required for any production optimization subsequently adopted.

## Replacement direction and safeguards

The next design should expose aggregate ownership and access in checked CFG
instead of treating every operation as an opaque generic host call. Compare:

- Logical value headers that share backing without allocating a GC wrapper for
  each value copy. Mutations must detach backing when required; equality, roots,
  optional/variant containment, layouts, and ABI values must remain coherent.
- Verified read-only borrowing that suppresses copies only when owner lifetime
  and mutation exclusion are proven. Escapes, unknown calls, globals and awaits
  must end the borrow or materialize an independent value. Continuation spills
  must preserve roots and cannot retain an unproved borrowed handle.
- General route indexing that reduces aggregate work by avoiding unrelated
  candidates. Preserve registration order for incomparable patterns and selected
  route decoding, including malformed path parameters, 400 and 404 responses.

Simply returning an existing mutable heap handle from `record_get` or
`array_get` is invalid: subsequent mutation could alter an independent value.
Neither suppressing GC nor introducing a benchmark-only route table is selected.
Before implementation, establish CPU cost and ownership contracts for the chosen
representation, then compare equivalent old/new ordinary product runs. Expected
end-to-end gain remains unknown.

## Mature mechanisms

[Swift Ownership SSA](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md)
expresses ownership and borrowing in the intermediate representation. The VJ
design inference is to make copy/borrow decisions explicit and verifiable in
CFG, rather than silently aliasing mutable handles. Swift's model is a comparison
source, not an already implemented VJ contract.

[Go HTTP routing](https://go.dev/src/net/http/routing_tree.go) branches on host,
method and path segments, with backtracking where needed. Its indexed candidate
selection is relevant, but its precedence and conflict rules differ from VJ's
registration-order behavior. A direct copy of first successful leaf selection
would need a semantic proof or a deliberate language/library contract change.

## Reproduction and evidence

[Run admission](../plan/evidence/cpp-host-allocation-census-2026-10-02/diagnostic-runs.json),
[typed deltas](../plan/evidence/cpp-host-allocation-census-2026-10-02/cpp-typed-slot-interpreter-host-delta.json),
[AOT deltas](../plan/evidence/cpp-host-allocation-census-2026-10-02/cpp-whole-program-aot-host-delta.json),
[golden checks](../plan/evidence/cpp-host-allocation-census-2026-10-02/golden-results.json),
and [45-file checksums](../plan/evidence/cpp-host-allocation-census-2026-10-02/SHA256-MANIFEST.json).

The archive preserves raw dumps, logs, helper scripts, before/instrumented source,
source hashes and binary hashes. Retained binaries remain in
`zig-out/performance/cpp-host-allocation-census-2026-10-02`.
From the repository root and the frozen source snapshot, run that stage's
`build_two.py`, `check_golden.py`, `run_census.py`, and `summarize_hosts.py` in
sequence. Build/run helpers reject input or binary identity changes.

No Rust source was modified. No Node comparison was performed with the
instrumented products. The last adopted uninstrumented performance checkpoint
remains native global code generation; the overall goal remains incomplete.
