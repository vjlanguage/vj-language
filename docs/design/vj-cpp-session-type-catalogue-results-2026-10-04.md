# Session type catalogue implementation

Status: C++ catalogue implemented, reviewed and exercised with standalone component
fixtures. It is not wired into source lowering or product sessions yet. Public
cutover and application performance remain unaccepted.

## Contract

`SessionTypeCatalogue` assigns stable nonzero IDs to execution-facing checked type
nodes. Individually owned records keep old node addresses pinned through catalogue
growth. Each prepared submission owns copied nodes, translated child/nominal edges,
private index entries and the capture-local-to-session identity map. The catalogue
publishes none of them before commit. A pending preparation excludes another
preparation; abandoning it releases the guard without publishing IDs.

Nominal tokens are required exactly for record/variant nodes. They refer to an
authenticated declaration instantiation in the same frontend session; this class
does not issue or authenticate tokens. Distinct tokens remain distinct even with
equal schemas. Reusing one token requires an equivalent immutable schema, including
field names and variant tags. The frontend issuer and generic-instantiation identity
ledger still need implementation before product use.

Structural lookup uses a coarse ordered-label index and exact graph-pair traversal.
The visited pair set terminates recursive comparisons without native stack recursion.
Equivalent one-node and two-node recursive unfoldings can reuse one accepted ID.
No name or hash establishes structural equality. Candidates translate all stored
edges after their mappings are complete. Preparation reserves record/index vector
capacity; commit transfers owned records and preallocated map nodes without user
execution, callbacks or further allocation under the serialized-owner contract.
The candidate and all borrowed node pointers require the catalogue to outlive them.

## Verification and review

[Corrected command acquisition](../plan/evidence/cpp-session-type-catalogue-2026-10-04/corrected-commands.json) (unavailable)
records four successful compile/run commands, ordinary and ASan/UBSan. Tests cover
private preparation, exclusion and abandonment/retry, idempotent commit, pinned
old addresses and IDs, recursive equivalence across captures, distinct scalar
kinds, repeated/distinct nominal tokens, absent-token rejection and changed
nominal field-type rejection without catalogue growth. The initial acquisition did not build the CMake target; subsequent
selected-build evidence is recorded below.

The first fixture execution failed because a changed-schema input omitted its
record field name; checked graph capture correctly rejected that malformed input.
The failed command, output and original source are retained separately. Corrected
source and command identities are explicit. This acquisition is unsealed and does
not cover complete header dependencies or allocation-failure injection.

C++ review found no confirmed correctness issue in recursion, stable identity or
prepared publication. It identified two important remaining gates: worst-case
structural lookup cost and broader nominal/allocation tests. Same-label buckets
may hold many distinct types; each comparison allocates traversal/visited storage
and can revisit deep graphs. Admission is not claimed to be linear or bounded by
new nodes alone. Any future performance conclusion must include this owner in
ordinary product measurements.

## Integration gates

- Authenticated frontend nominal tokens and immutable accepted semantic ownership.
- Same-token field/variant name and tag changes, generic instantiations, deep
  distinct graphs, prepare allocation failure and allocation-free commit checks.
- Scalable structural indexing informed by representative type-catalogue costs.
- Source/type/literal/global/function coordinated preparation and publication.
- Product source fixtures and five build-selected product acceptance.

Backend/automation benefit: retained callable and aggregate identity across checked
work. Agent benefit: explicit identity map and prepare/commit lifecycle. Placement:
compiler/runtime session metadata; no new language syntax or standard-library API.
Complexity cost: stable recursive structural comparison and nominal provenance.
No Rust code changed. No startup, throughput, latency or memory benefit is claimed.

## Subsequent failure gates and selected build

The current implementation reuses minimum-index equivalence representatives already
proved by `CheckedTypeGraph` within each capture. Nominal nodes are distinct
terminals in that partition; their explicit token/schema checks remain in effect.
This avoids repeating candidate structural comparisons for equivalent captured
nodes. Cross-capture coarse-bucket cost remains unresolved; no linear admission or
application performance claim follows.

Expanded tests reject same-token changes to field names and variant names/tags.
The allocation fixture recreates an accepted catalogue for every failure position,
injects one preparation allocation failure, verifies old count and pinned address,
then retries. It reaches the first successful uninjected path after 27 injected
positions. Commit and repeated commit prohibit ordinary scalar `operator new`.
The current vector/map allocations use that form; the fixture does not intercept
array or over-aligned allocation operators. No production allocator is replaced.

[Eight fresh compile/run commands](../plan/evidence/cpp-session-type-catalogue-failure-gates-postprobe-2026-10-04/commands.json) (unavailable)
pass normally and under ASan/UBSan. The compiler-emitted dependency records identify
16 inputs, whose hashes match pre-acquisition values. Project input bytes are
copied, and the external SDK metadata is hash-identified. These are explicit
non-system dependencies, not a complete compiler/toolchain identity archive.
This acquisition remains unsealed.

[Actual Typed build and execution](../plan/evidence/cpp-session-type-catalogue-failure-gates-bound-2026-10-04/typed-commands.json) (unavailable)
configure and build both registered tests in Release `cpp-typed-slot-interpreter`
and execute them successfully. The target's parent library and build registration
are exercised; this does not establish that product source lowering uses the new
catalogue. Other current-generation selected products remain unqualified for this
delta.

The first failure-gate acquisition passed all eight test commands but stopped at
archival admission because SDKSettings.json was not initially pinned. A subsequent
acquisition encountered a build-owner global `ps` timeout after a successful
compiler exit. Both failures remain retained. The build-owner root was corrected:
kernel-confirmed group absence skips global scanning, while an observation timeout
keeps ownership live for bounded retry. Six owner regression tests pass.
[Owner fix evidence](../plan/evidence/cpp-build-retirement-probe-2026-10-04/regressions.json) (unavailable).
The final acquisition uses the corrected owner and pre-pinned SDK input.

C++ and general reviews found no actionable correctness issue. Cross-capture
indexing, frontend token authentication, generic nominal identity and complete
product admission remain gates. All 3,399 pinned Rust/Cargo hashes remain unchanged.

## Later algorithm replacement

The coarse bucket algorithm and 27-position failure record above describe their
captured generations. Current source uses dependency-ordered exact interning for
acyclic structural components, with recursive-only search buckets. The fresh
[algorithm results](vj-cpp-session-type-scc-index-results-2026-10-04.md) record the
updated tests and 35-position allocation fixture; old product results are not
assigned to the replacement.
