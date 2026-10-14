# C++ Compilation Session Cost and Replacement Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: diagnostic attribution and loader ownership implemented. Immutable builtin
ownership and direct checked-CFG production remain proposed.

[Loader ownership implementation, final measurements, and remaining correctness limits](vj-cpp-compilation-loader-ownership-result-2026-10-02.md).
The initial diagnostics alone establish no performance gain. Rust implementation files were
not changed. Earlier benchmark results apply only to their retained binaries.

## Evidence

The typed-slot ReleaseFast product was built through the guarded build command.
Three ordinary `vj run vjblog/api.vj` executions each validated all 19 public-read
response contracts. Profiling uses the existing source-interface diagnostic flag;
added clocks and output are disabled when that flag is absent.

[Complete attribution, source and binary hashes, trace events, validation, and reproduction helper](../plan/evidence/cpp-semantic-initialization-attribution-2026-10-02.json).

| Diagnostic interval | Round 1 ms | Round 2 ms | Round 3 ms |
| --- | ---: | ---: | ---: |
| 51 module preprocessors | 0.051 | 0.055 | 0.052 |
| 51 module type context initializations | 0.012 | 0.012 | 0.012 |
| 51 analyzer constructors | 1.443 | 1.523 | 1.453 |
| 51 builtin registrations | 7.230 | 7.860 | 7.240 |
| 51 predefined macro symbol installations | 0.013 | 0.019 | 0.027 |
| Module semantic analysis sum | 7.691 | 7.928 | 7.721 |
| Complete semantic phase, including graph preparation | 33.358 | 34.788 | 34.220 |
| Generic IR generation | 16.255 | 16.533 | 18.045 |
| Checked program lowering | 6.575 | 6.335 | 6.664 |

Rows are nested intervals, not additive independent startup costs. Setup logging
is excluded from semantic analysis and included in total/residual cost. Values
are rounded per module before summation. Diagnostic output perturbs timing; these
three runs are attribution evidence, not equivalent uninstrumented Node pairs.
The earlier approximately 75 ms generic-IR observation is historical and must not
be reused as the current cost. No measured savings can be inferred by subtracting
these intervals: replacement work still has to perform necessary semantics.

## Design mechanisms observed before loader replacement

`module_loader_analyze_parsed_source` creates one `TypeContext`, analyzer, and
builtin environment per imported module. `semantic_register_builtins` allocates
symbols and function types repeatedly. `type_function` allocates a new mutable
function type rather than canonicalizing that call. This confirms repeated
construction; the individual allocation and lookup costs have not been sampled.

`semantic_analyzer_create` also constructs a default module loader and discovers
its standard-library root. Module analysis then overwrites that loader with the
compilation graph loader. The destructor frees its loader despite the field's
borrowed-owner documentation. This is a separate ownership defect. Constructor
cost is much smaller than builtin installation in this workload; fixing it alone
cannot explain or remove the full startup gap.

Generic IR generation and checked-program lowering remain two production
representations. Removing the former requires a complete checked-facts producer,
not bypassing validation or restricting the benchmark to a supported subset.

## Mature implementation references

[Rust compiler type context](https://rustc-dev-guide.rust-lang.org/ty.html)
provides program-wide canonical semantic types, common types, and arena-bound
lifetimes. [Go compiler universe initialization](https://go.dev/src/cmd/compile/internal/types/universe.go)
provides centralized initialization of its predefined type universe. These are
ownership and identity examples, not evidence that either implementation can be
copied unchanged into VJ.

## Proposed replacement contract

1. One compilation session owns the canonical module graph, authenticated package
   identities, type storage, immutable builtin declarations, and checked facts.
   Module analyzers borrow session resources; destroying a module analyzer never
   destroys the session loader or shared type storage.
2. Module scopes contain their own declarations and imports. Lookup consults an
   immutable builtin environment without copying its symbols into each module.
   Local shadowing, exports, host identity, effect metadata, and diagnostic source
   locations retain explicit rules.
3. Inference variables and declaration completion remain separately owned mutable
   state. Interned builtin signatures are never modified by inference, nullable
   conversion, generic substitution, overload insertion, or arity adjustment.
   Session-owned types contain no pointers into shorter-lived module arenas.
4. The checker publishes resolved declaration identities, types, effects, closure
   captures, and body validation state. Backend generation consumes these facts;
   it cannot silently rerun an independent resolver with different semantics.
5. Produce checked typed CFG from validated source facts. Preserve edge-specific
   phi uses, suspension spills, evaluation order, error propagation, and host
   capability contracts. Delete the superseded generic-IR production path after
   coverage and equivalence gates pass. Do not retain permanent parallel paths.
6. Failed checking prevents all application side effects, including failures in
   uncalled imported bodies. A failed session releases its owned resources once.
   Complete checking remains a startup requirement.

The existing mutable `Symbol*` and `Type*` APIs make simply sharing today's
builtin pointers unsafe. A global cache, per-module clone, benchmark-only loader,
or delayed checking would not implement this contract.

## Implementation order and acceptance

First audit every writer to builtin symbols/types and every analyzer loader
assignment. Establish explicit session ownership and read-only builtin lookup;
remove discarded loader creation and per-module builtin construction together
with their replaced owners. Then publish complete checked facts and replace the
IR producer component by component. This order establishes the lifetime and
identity invariants required by the backend replacement.

Acceptance covers multiple modules, local shadowing, reexports, recursive types,
generics, contextual lambdas, async lifetimes, error diagnostics, repeated sessions,
and analyzer destruction. Existing positive and negative ordinary-command
fixtures remain required. Run controlled uninstrumented before/after pairs and
fresh Node comparisons for the same application and workload, recording readiness,
first valid response, throughput, p95, CPU/valid response, and memory separately.
Expected direction is lower repeated setup and fewer representation-building
passes; exact savings and the final Node ratio remain unknown.
