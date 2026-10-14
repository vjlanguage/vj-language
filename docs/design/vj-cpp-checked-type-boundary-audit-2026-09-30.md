# C++ Checked Type Boundary Audit

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: source-backed audit with partial C++ type preservation implemented.
The complete frozen checked type owner and execution representation remain
incomplete. This is not an application performance result.

## Evidence

The standard source inventory covers 16 modules and 88 public function
signatures. Fourteen modules import compiler-provided intrinsic facilities.
Original files, line positions and content hashes are recorded in
`../plan/evidence/cpp-required-standard-interfaces-2026-09-30.json`.
This textual inventory does not prove semantic or runtime acceptance.

The complete source application currently stops at missing intrinsic modules.
However, registering their names alone would expose another shared blocker:
`scalar_value_type` in cpp_checked_scalar_lowering.cpp accepts Bool, integer and
String only. Before this change, source AST nullable types and semantic union
types became IR_TYPE_ANY, erasing alternatives before the product backend
boundary. The C++ path now retains explicit Null, Nullable and Union nodes;
the scalar product adapter still cannot execute those types. All five source
execution schemes share that adapter. This is
a source integration limitation, not evidence for the historical 2.34 CPU ratio.

## Required application contracts

| Facility | Required semantic/execution boundary |
| --- | --- |
| env lookup | String-or-null, narrowing and null constants |
| fs metadata and writes | Typed record, nullable Int field, Bytes ownership |
| db query and transactions | Capabilities, arrays, SQL value alternatives, lifetime |
| http and router | Records, headers, Bytes, closures, async tasks and settlement |
| URL parsing | Arrays of typed records, nullable String, indexed iteration |
| crypto | Key capability, nullable/error results, byte/string ownership |
| JSON | Recursive value alternatives, arrays/objects, field/index access |
| clock sleep | Async Void completion, timers, cancellation/reclamation |
| string split | Owned array of strings, indexing and mutation semantics |

These are functional requirements of the actual application source, not
optional benchmarks or simulated feature lists.

## Mature implementation mechanisms

Rust distinguishes parsed/HIR types from compiler semantic types and retains
interned TyKind information in its type context. This supports a checked type
owner with stable identities rather than recovering source meaning from a
machine payload. Reference: https://rustc-dev-guide.rust-lang.org/ty.html and
https://rustc-dev-guide.rust-lang.org/memory.html.

Go explicitly separates its syntax/type checker from compiler types. The
compiler types carry structural and named-type information for subsequent
lowering. Reference: https://go.dev/src/cmd/compile/README and
https://github.com/golang/go/blob/master/src/cmd/compile/internal/types/type.go.

The transferable mechanism is explicit ownership and retained semantic type
identity; Rust lifetimes, Go interface representation, and either language's
complete frontend need not be copied. Type interning costs memory and requires
careful publication of recursive declarations. It does not itself imply faster
application startup or execution.

## Selected implementation order

1. Make the C++ checked-program owner retain an immutable semantic type graph.
   Preserve nullable/union alternatives, array elements, nominal declaration
   identity, record fields and function effects before machine lowering.
   A source nullable type must not become unconstrained Any.
2. Define representation and operations from that graph. Distinguish semantic
   alternatives from machine storage: null is a real alternative; Void is no
   value; opaque host capabilities require owner/generation validation.
3. Implement these value/call operations under interpreter, native and trace
   execution. Tiered and AOT inherit the relevant contracts. Verify roots at
   allocations, suspended callers, mutation and task settlement.
4. Declare intrinsic signatures from one compiler-owned registry using those
   type identities; bind them only to real C++ implementations. Build no dummy
   module exports and no permanent legacy VM adapters.
5. Bring the whole application through full static checking and ordinary
   product execution, then perform the fixed equivalent Node.js benchmark.

## Ownership and failure invariants

Compilation owns canonical type identity. The frozen checked program owns the
metadata required by execution and artifacts, without borrowed parser or
semantic pointers after compiler teardown. Publish recursive nominal identities
before traversing edges; never recursively expand aliases without cycle bounds.

Execution owns values, host capabilities and task state. Type metadata is
immutable and not a GC root. Mutable records/arrays follow the selected value
and copy-on-write contract. GC traces values from exact alternatives and field
layouts; it must not treat an arbitrary integer as an owner handle. Invalid
source contracts fail before main, while host errors propagate according to
the checked result/failure contract.

Unknown type information is a compilation failure, not a fallback to Any.
Artifact type identities must be versioned and validated with source/compiler
identity. Until a representative benchmark supports a specialized layout,
choose one correct shared semantic contract for all five schemes.

## Acceptance

### Implemented preservation subset

The C++ source AST and semantic type conversions retain Null, Nullable and Union
metadata. Recursive union identities are published before converting their
children. The compilation module tracks and destroys the resulting graph with
cycle protection. Missing union members and nullable children are rejected.
Existing non-C++ conversion behavior is unchanged.

`tests/ir/test_cpp_checked_type_graph.cpp` passed against the native-baseline
compiler core. It checks nullable and null distinctions, recursive union/array
edges, cache reuse, module ownership after builder teardown, and invalid-union
cleanup. The ordinary source string-comparison fixture also passed. The review
found no remaining concrete issue in this subset.

This does not establish a complete lifetime-independent semantic graph: other
metadata still carries borrowed semantic pointers, and nominal identity and
effects require further ownership work. No new runtime representation, nullable
source execution, host facility or application benchmark is claimed.

First cover source type preservation and recursive type graph publication.
Then exercise real nullable env lookup, filesystem metadata, byte writes,
JSON recursive values and request/response records through all five source
schemes. Verify identical public behavior, failure handling and ownership.
Complete ordinary launcher/distribution acceptance separately. Only the full
fixed application can establish startup, throughput, p95, CPU and memory
performance. Current application metrics remain Unknown. No Rust implementation
files were changed during this audit.
