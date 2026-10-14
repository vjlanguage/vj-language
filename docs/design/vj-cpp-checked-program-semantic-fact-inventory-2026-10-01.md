# C++ Checked-Program Semantic-Fact Inventory

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Current revision correction (2026-10-02)

The earlier phase numbers below are historical. Three current retained-binary diagnostics are recorded in [current startup attribution](vj-cpp-current-startup-attribution-2026-10-02.md). Do not use 44/75 ms as current semantic/IR cost or as an expected rewrite benefit. Direct checked-CFG generation remains unimplemented.

**Status: source-backed design input. No implementation or performance gain is claimed.**

## Evidence revision: bound definition ownership

The phase figures below describe the earlier revision and must not be treated as current performance. Subsequent operation attribution confirmed repeated filesystem resolution after semantic binding: 2,973 semantic owner calls took 29.37–30.00 ms in compilation diagnostics. C++ semantic consumers now read checked module-graph identity. Ten uninstrumented interleaved pairs reduced readiness from 171–176 ms to 141–147 ms, with candidate/Node medians of 2.296–2.349. Earlier IR owner consumption was a separate change. Neither change removes full static checking. See the [semantic ownership result](vj-cpp-semantic-bound-definition-owner-result-2026-10-01.md). Remaining generic-IR replacement benefits are still unmeasured; the older phase-level assessment below is historical design input.

## Current attribution checkpoint

The old 63.7/75.6–78.9 ms phase figures below are historical. The latest
five-strategy ordinary public-read result is recorded in the
[root-liveness result](vj-cpp-root-liveness-bitset-result-2026-10-01.md).
It does not establish whole-application or graceful lifecycle acceptance.

A new source-backed candidate was quantified before selecting a rewrite:
`ir_builder_track_type` scans the module's pointer table and reallocates its
storage for each newly retained node. Three explicitly instrumented ordinary
C++ typed-source processes each recorded 2,220 visits, 464,801 pointer
comparisons, and 844 successful reallocations. Outer traversal time was
0.175–0.179 ms. Recursive visits are counted separately but their time is not
summed twice. Diagnostics perform no per-comparison counter branch; an earlier
probe with such a branch inflated this interval to approximately 0.65 ms.

This candidate does not explain the remaining startup gap. No type-container
rewrite is selected on this evidence. The existing function profiler also
recorded 441 bodies per process, with an average inclusive sum of 8.414 ms;
that sum is attribution only, not a complete IR phase or an end-to-end benchmark.
The next attribution must account for non-body graph assembly and the semantic
fact publication boundary before selecting a direct CFG producer.

[Operation counts, source identity, workload, and response qualification](../plan/evidence/cpp-ir-type-registration-attribution-2026-10-01.json).

## Decision context

The ordinary C++ VJBlog source path still takes roughly 3.5 times Node's
time to the first valid response. Existing phase traces attribute about
63.7 ms to source-interface preparation, 75.6–78.9 ms to generic IR creation,
6.5–6.7 ms to checked-CFG lowering, and about 9.5 ms to typed-program setup.
Entry parsing is about 1.3 ms. These are instrumented phase timings, not
independent additive costs. Source-interface promotion in parallel did not
move end-to-end startup, and reachable-body IR construction moved work without
producing a stable end-to-end gain. See the [phase evidence](../plan/evidence/cpp-native-startup-stage-probe-current-2026-10-01.json),
[reachable-IR experiment](../plan/evidence/cpp-ir-startup-eager-reachable-interleaved-2026-10-01.json),
and [interface-promotion experiment](vj-cpp-parallel-source-interface-result-2026-10-01.md).

The current concrete boundary is:

```text
AST + semantic symbol tables -> generic IRModule -> checked C++ CFG -> backend
```

The C++ product runner receives an `IRModule`; `CheckedScalarProgramSet::lower`
then walks the selected entry's reachable IR functions and copies them into
backend-neutral scalar CFG tables. The question is whether the generic IR
boundary performs enough repeated resolution and representation work to
justify replacing this handoff. That remains a hypothesis to measure, not a
proven root cause.

## Facts the current path preserves

| Fact needed by checked execution | Current owner or source | Design consequence |
| --- | --- | --- |
| Expression result type | Semantic analysis writes `ASTExpr::inferred_type`; the IR builder may convert it to `IRType` or recover a type from symbols and children. | The checked program needs a canonical type reference per expression, including contextual and inferred types. |
| Local and imported name binding | Resolver/type checker symbol tables; IR generation repeats `symbol_table_lookup` in expression translation and type recovery. | Checked references must carry stable symbol identity; lowering must not redo spelling-based lookup. |
| Call target and generic specialization | `ASTCallExpr` currently contains callee syntax, type arguments, and value arguments, but no resolved target or instantiated signature. Call lowering recognizes built-ins and enum constructors from syntax/symbol lookups. | Semantic checking must publish the chosen callable, instantiated type arguments, implicit receiver, and conversion plan. |
| Nominal field and module-member resolution | Semantic module symbols plus IR-builder fallback paths that search imported module tables and metadata. | Preserve canonical nominal/type/member identities, including reexports and aliases, in the checked result. |
| Control flow and value identity | Generic IR creates basic blocks, SSA values, phi nodes, and terminators; `CheckedScalarProgram` maps them into CFG-local IDs. | A direct checked-program producer must define stable program-wide function IDs and per-function block/value IDs, and preserve phi edge semantics. |
| Closures and captures | IR lambda lowering produces synthetic functions and capture metadata; C++ lowering turns this into function IDs and capture descriptors. | Capture order, mutability, and environment layout must be explicit checked facts, not inferred during backend lowering. |
| Async suspension | Generic IR carries Task-related types and suspension operations; C++ CFG lowering records completion types and liveness inputs. | Async result types, resume edges, spills, cancellation/error paths, and source locations need explicit representation before the backend boundary. |
| Host calls | The product runner scans `IRModule` declarations, checks them against the host contract registry, then passes `CheckedHostBinding` values into lowering. | Host identity, signature, result layout, and required service ownership should be attached to the checked declaration before backend initialization. |
| Source diagnostics | Parser, resolver, semantic analyzer, and IR builder each retain source locations/errors. | Removing generic IR cannot move language errors to runtime or lose equivalent spans and categories. |

Source references: [`ASTExpr` and `ASTCallExpr`](../../include/vj/ast.hpp),
[`ir_builder_get_expr_type` and call lowering](../../src/ir/ir_builder.cpp),
[`CheckedScalarProgramSet`](../../engine/cpp/include/vj/cpp_checked_scalar_lowering.hpp),
and [C++ product handoff](../../engine/cpp/src/cpp_product_runner.cpp).

## Confirmed waste and open hypotheses

Confirmed from source:

1. The selected C++ backend does not consume generic IR directly. The product
   runner first builds the generic module, then checked-CFG lowering traverses
   and copies the executable graph into a second representation.
2. `ASTCallExpr` has no semantically resolved target. Generic IR generation
   performs call and member lookup and contains syntax-specific handling for
   built-ins, enum variants, imported functions, and overload/type recovery.
3. `ir_builder_get_expr_type` contains paths that recurse through symbol types
   and initializer expressions when an expression type is unresolved or too
   dynamic for direct use. Many lowering call sites consult this helper.

Not yet established:

1. The amount of the 75.6–78.9 ms IR phase spent on resolution versus creating
   blocks, instructions, constants, globals, closures, and module metadata.
2. How many generic IR functions, instructions, and values are copied into the
   C++ checked graph, and what fraction is required before listener startup.
3. Whether the 63.7 ms source-interface phase is dominated by parsing
   dependencies, declaration graph construction, repeated promotion, or
   symbol-table/type-graph allocation in the current revision.
4. Whether removing the generic IR handoff reduces cold startup once checked
   facts, CFG tables, host bindings, globals, and runtime constants are built.

## Function-Level Diagnostic

A one-run diagnostic of the ordinary C++ VJBlog source path recorded 441 IR
function-body builds totaling 63.587 ms of inclusive function time. The slowest
body took 2.527 ms; the top three took 6.161 ms combined. These per-function
durations are nested/inclusive and are not additive to the 78.193 ms program
IR phase. They show that no single pathological function explains the phase:
the cost is distributed across hundreds of function bodies. The paired
startup trace records 57.235 ms in source-interface preparation, 59.746 ms in
the enclosing semantic-analysis interval, 78.193 ms in IR generation, and
6.765 ms in checked-CFG lowering. Intervals overlap and must not be summed.

The source-interface pass report attributes more than 1 ms in individual
modules to type resolution and validation, including `authLoginRoutes`,
`mediaMutationRoutes`, `postMutationRoutes`, and
`taxonomyMutationRoutes`; the aggregate promotion interval remains much
larger than the handful of reported module passes. The current instrumentation
does not yet account for that remainder by operation. This is evidence against
a one-function fix, not proof that any one compiler pass is the sole cause.

The raw diagnostic outputs are
[`cpp-vjblog-ir-function-profile-2026-10-01.tsv`](../plan/evidence/cpp-vjblog-ir-function-profile-2026-10-01.tsv)
and
[`cpp-vjblog-startup-profile-2026-10-01.jsonl`](../plan/evidence/cpp-vjblog-startup-profile-2026-10-01.jsonl).
They came from one ReleaseFast run with profiling enabled and one validated
HTTP response. The profiler adds overhead; these files are attribution
evidence only and are not performance benchmark results.

## Resolver-Removal Probe

A C++-only probe skipped function-body type resolution while retaining the
existing `TypeChecker` validation pass. The ordinary VJBlog run then failed
before listener startup: `apiPolicies` had a checked `Handler -> Handler`
signature, while IR lowering saw the returned lambda as `Handler -> int`.
The function-body resolver therefore publishes inferred/contextual facts that
the validation pass does not currently publish for later IR consumers. Simply
deleting one pass is incorrect. A valid one-pass redesign must make semantic
checking itself produce the complete checked facts consumed by execution; it
cannot keep the current IR contract while omitting those facts. The failed
selector was removed, so the product path has no typechecker-only mode.

## Current Root-Cause Assessment

The strongest supported diagnosis is architectural and distributed: the
product pays for full imported-module semantic work, builds generic IR bodies
across the program, then copies the executable subset into checked CFG. The
current evidence establishes the cost centers, but not yet the fraction of IR
time spent on repeated symbol/type lookup versus instruction construction, or
the exact operation accounting for the remaining interface-promotion time.
The next implementation should replace the AST/symbol-table-to-generic-IR
handoff with a canonical checked representation produced by semantic analysis,
then feed the C++ backends directly. Preserve full transitive static checking
before side effects. Measure each removed traversal and allocation, and only
keep the replacement if ordinary-path startup and first-valid-response
benchmarks both improve without correctness or runtime regressions.

This direction follows a concrete mature-compiler boundary. Rust's HIR body
type-check query records inferred and resolved facts in compiler-owned tables
that later lowering consumes; VJ needs the same property so execution lowering
does not rediscover names or infer types. Go's compiler likewise moves from its
type-checked syntax tree into Unified IR, preserving one compiler-owned semantic
representation boundary. These are mechanisms to adapt, not a requirement to
copy their exact IRs. V8's preparser defers full parsing and executable
compilation of function bodies, but it does not perform VJ's required complete
static type check. For VJ, only executable lowering can be deferred after
semantic facts for every body are complete. The C++ runtime already has lazy
function declarations and a first-call body-installation ABI; the missing work
is an owner that can safely materialize checked facts/CFG on demand and keep
the compilation session alive. This path must be measured through ordinary
`vj run`, including both listener readiness and first valid response.

Primary design references: Rust's [HIR type-checking overview](https://rustc-dev-guide.rust-lang.org/hir-typeck/summary.html),
Go's [compiler architecture](https://go.dev/src/cmd/compile/README), and V8's
[lazy parsing design](https://v8.dev/blog/preparser).

Therefore no single operation is named as the startup root cause yet. Phase
timing proves where wall time is spent in one instrumented build; it does not
prove which sub-operation or ownership boundary can remove that cost.

## Candidate design

Keep the existing complete parser and semantic-check contract initially. Extend
the semantic result into an owned checked-program input containing:

- canonical package/module/symbol and nominal-type IDs;
- one selected call target and instantiated signature for every call;
- contextual expression types and explicit coercion/conversion operations;
- selected field/member/host identities, not names to resolve again;
- canonical function/closure identities and ordered capture metadata;
- structured control-flow blocks, value definitions, phi inputs, and
  terminators;
- async completion types, suspension edges, live-value sets, and source spans;
- global initializer order, constant roots, host service requirements, and
  compile-time versus runtime declaration boundaries.

The C++ backend consumes this checked result directly. Generic `IRModule`
should leave the ordinary C++ product path only after the new owner can fully
represent the benchmark application's required semantics and passes the same
diagnostic and runtime gates. This design does not relax full static checking
of uncalled bodies or dependency modules.

An initial implementation comparison may select the producer at build time
with an explicit frontend flag, while retaining each of the five existing
`-Dcpp-solution` backend selections. Both producers must consume the same
checked semantic result and ordinary source command. The comparison path is
temporary and must be removed after acceptance; it is not a prepared-workload
or test-only runtime shortcut.

## Required measurements before implementation

Add product-side counters to an instrumented diagnostic build, then remove or
compile them out of ReleaseFast:

1. Time and count resolver/type-recovery queries performed during IR building.
2. Count emitted generic IR functions, blocks, instructions, values, globals,
   constants, closures, and imported support declarations.
3. Count checked-CFG functions, blocks, instructions, phi inputs, host bindings,
   captures, globals, and bytes allocated while lowering.
4. Attribute source-interface time to graph parse/load, declaration indexing,
   type publication, and body checking without summing overlapping timers.
5. Validate that instrumentation does not change benchmark behavior; use the
   ordinary uninstrumented ten-pair benchmark for any performance claim.

These counts determine whether direct checked-program emission removes work or
merely relocates it. If IR lowering performs little repeated lookup or the
checked CFG accounts for most of IR time, this proposal must be revised before
building a replacement producer.

## Acceptance

- Full transitive static checking, including uncalled bodies, remains before
  `main` and all user-visible side effects.
- Semantic errors retain equivalent rejection timing, category, and source
  location.
- The checked representation owns all IDs, type/layout metadata, source spans,
  host signatures, closures, globals, and async liveness for its lifetime.
- All five C++ backend flags execute identical VJBlog route contracts through
  ordinary `vj run`; no route-specific producer behavior is allowed.
- At least ten counterbalanced, uninstrumented pairs show a statistically
  stable improvement in cold first-valid-response time. Throughput, p95, CPU
  per validated response, and RSS are reported in the same family and cannot
  regress past their current gates.
- Warm-artifact startup, complete application equivalence, and all other
  required language semantics remain separately measured; no three-route
  result is represented as whole-application completion.
- Rust, FFI, and Cargo remain untouched while any C++ design still has a
  plausible implementation and measurement path.
