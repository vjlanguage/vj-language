# C++ Canonical Checked-Program Pipeline

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Current product cutover (2026-10-02)

**Status: implemented for the ordinary C++ source command; five-strategy cold-source
public-read comparison completed. Full application acceptance remains incomplete.**

The C++ `run` entry now passes the completely checked `SemanticAnalyzer` session
to `CheckedSourceProgram::lower_checked_graph` before any entry `IRBuilder` is
created. The runner no longer accepts `IRModule`, validates IR host declarations,
or invokes `CheckedScalarProgramSet::lower`. Host services bind compiler-owned
nominal graph nodes and runtime layouts. Database, filesystem, JSON, rate limiting,
and HTTP bindings all use the checked-source owner.

The direct and indirect host-call producers share completion encoding: aggregate
contracts carry the owned runtime layout; Task and primitive contracts carry their
registry identities. The real application exposed the original mismatch through
`CryptoLoadVerificationKey`. The limiter fixture now checks the same layout ABI
for both direct and callback-mediated calls.

The Debug typed-slot frontend suite and product build passed. Ordinary `vj run
vjblog/api.vj` returned valid 200 responses for `/health`, `/api/posts`, and
`/api/metadata` using an isolated SQLite fixture. See
[route evidence](../plan/evidence/cpp-direct-source-product-route-smoke-2026-10-02.json).
This is correctness smoke evidence, not a Node benchmark, long-run acceptance,
or graceful-shutdown acceptance. All five strategies were subsequently rebuilt
and compared over 50 qualified pairs and 1,000,000 validated load responses; see
[five-strategy results](vj-cpp-direct-source-five-result-2026-10-02.md). Typed-slot
passes the measured cold-source public-read gates; the four other strategies
fail p95 and CPU gates. Hot startup and wider workload acceptance remain unknown.

Source definite-initialization validation now belongs to semantic admission,
before executable-closure pruning. Lexical discovery independently validates
uncalled and unreachable callable bodies; flow facts validate reads and closure
captures. Branch facts intersect, loops retain zero-trip paths, and guarded or
non-exhaustive matches retain unmatched paths. The frontend suite rejects five
invalid forms both in main and in uncalled functions, two invalid match forms,
an unreachable lambda, and an uncalled imported body. A rebuilt ordinary command
also rejected the uncalled-body fixture before entering execution. See
[admission evidence](../plan/evidence/cpp-source-initialization-admission-2026-10-02.json).

This checker is conservative for enum exhaustiveness without wildcard coverage,
constant-condition loops, and exceptional/deferred control flow. It does not
implement ownership or borrow checking. Existing CFG initialization verification
remains a backend invariant check. Remaining lifecycle and equivalent benchmark
gates still prevent a claim that the complete goal has been achieved.

The 44/75 ms semantic/IR figures below are historical. They do not establish the
current cost distribution or predict the benefit of this replacement. V8's
[AST-to-bytecode pipeline](https://v8.dev/blog/background-compilation) motivates
avoiding unnecessary baseline executable conversions. Rust's
[MIR construction](https://rustc-dev-guide.rust-lang.org/mir/construction.html)
provides a reference for checked control-flow construction; neither source proves
that fewer representations alone make VJ faster.

## Historical design and earlier evidence

The following sections record earlier proposals and measurements. Statements that
the direct producer was unimplemented describe those revisions, not the current
product cutover.

## Current evidence and next replacement boundary

The phase timings below describe earlier revisions. They must not be treated
as the cost distribution of the current product after definition-owner,
namespace-owner, and launcher ownership repairs. The direct checked-program
producer remains a proposal; those ownership repairs are implemented.

The preceding ordinary-command measurements are recorded in the
[launcher ownership result](vj-cpp-selected-launcher-owner-result-2026-10-01.md).
For the typed-slot strategy, ten paired observations across 19 public-read
cases measured 113.956 ms readiness versus 61.318 ms for Node, with a
Node-relative ratio interval of 1.776–1.911. This is evidence for that workload,
not complete application acceptance. A controlled launcher comparison separately
confirmed a 19.0% startup reduction. Replacing the backend alone did not provide
the same reduction.

The subsequent current-revision diagnostic measured IR generation at 18–19 ms,
not 75 ms, and found 23.4–24.1 ms of compiler CLI work before source tracing.
The compiler still computed legacy artifact identity despite rejecting that
artifact format. Both legacy admission blocks are now excluded from C++ builds;
ten ordinary-command controlled pairs confirmed a paired startup ratio of 0.768
(95% interval 0.747–0.812). See the
[pre-source ownership result](vj-cpp-pre-source-artifact-owner-result-2026-10-01.md).
This attribution changed the implementation priority before a new IR producer
was built. Continue distinguishing required validation from rediscovery of
decisions already made by the checker. The previous 75 ms IR figure cannot justify
deleting an entire representation after its expensive owner lookups have changed.

The next architecture decision must specify which checked facts are published,
which existing traversals disappear, and which required operations remain. Compare
direct typed-CFG construction with a compact baseline executable representation
followed by hot-function optimization. Select from current measured costs and
language coverage; neither representation count nor familiarity with another
compiler proves an end-to-end improvement. Complete static checking remains
mandatory before side effects in both alternatives.

Lifecycle acceptance is also still incomplete. The
[ordinary-command shutdown check](../plan/evidence/cpp-ordinary-typed-graceful-lifecycle-2026-10-01.json)
found default SIGTERM termination in C++ versus normal exit in Node. Repairing
that correctness boundary is required for full application equivalence; it is
not a startup optimization and must not be reported as one.

## Problem statement

The measured C++ cold-source VJBlog path performs complete source-graph
validation, builds generic IR, and then lowers that IR into the checked CFG used
by the selected C++ execution strategy. An earlier instrumented diagnostic
attributes approximately 63.7 ms to source-interface preparation and 75.6 ms
to generic IR construction. Entry parsing is approximately 1.3 ms. Checked-CFG
lowering itself is approximately 6.5 ms. These are attribution measurements,
not benchmark scores; the diagnostic and its limits are recorded in the
[performance scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md#current-c-source-startup-phase-probe-2026-10-01).

Two earlier ideas have already been tested and rejected as performance
solutions: materializing generic IR only for reachable bodies, and promoting
independent source interfaces concurrently. The first moved work without
reducing end-to-end startup; the second had overlapping one-worker and
four-worker intervals. They must not be reintroduced as presumed wins.

The measured design question is whether C++ startup pays for two executable
representations when complete semantic checking is already mandatory:

```text
source graph -> AST -> semantic analysis -> generic IR -> checked CFG -> runtime
```

The request-path gap remains a separate end-to-end issue. This proposal does
not attribute it to SQLite, HTTP, or any other single layer.

## Proposed ownership

Replace the C++ product's generic-IR-to-checked-CFG handoff with one canonical
checked-program representation owned by the compilation session:

```text
source graph -> parsed modules -> complete semantic checking
             -> canonical checked program / typed CFG -> selected backend
```

The semantic checker remains authoritative for name resolution, types,
overload selection, conversions, captures, control flow, and diagnostics. Its
checked result must contain or reference the decisions required by lowering;
the backend must not repeat semantic inference. The canonical checked program
owns stable function and closure identities, module identities, source spans,
host-call declarations, and suspension/live-value information for the whole
program instance. All five C++ strategies consume this same representation.

This is a pipeline ownership change, not a second optional execution backend.
During migration, a temporary comparison harness may lower the same checked
input through both old and proposed representations. The comparison harness
must not be a product selector or a permanent compatibility path. Once
correctness and performance gates pass, remove the replaced production path.
The source-backed inventory of semantic facts, confirmed boundaries, and
unmeasured hypotheses is in the [checked-program fact inventory](vj-cpp-checked-program-semantic-fact-inventory-2026-10-01.md).

## Source graph and complete checking

The current source-interface phase exists to resolve module identities and
nominal declarations across imports, including cycles, before semantic
analysis. It must continue to reject invalid source in uncalled function
bodies before `main` or user-visible side effects. A faster pipeline cannot
weaken this contract.

The initial implementation should keep the proven module graph and semantic
checker unchanged, and measure them independently from checked-program
construction. The latest diagnostic places IR generation at 18–19 ms and complete graph
preparation/checking at 28–34 ms. The historical 75.6/63.7 ms figures no longer
justify a current gain estimate. Only after a checked-program prototype has
correctness evidence should the source-interface owner be reconsidered. A
separate redesign may then test whether declaration collection and body
checking can share one canonical module representation while preserving
dependency cycles and type identity.

The source-graph owner was separately tested with a 10-pair A/B at concurrency
1, 4, and 16. Retaining only parsed ASTs during graph discovery removed the
temporary shallow-interface promotion, but startup remained statistically
overlapping at about 211-213 ms versus 211-212 ms for the prior path. The
instrumented AST-only trace shows zero interface-promotion time and 43.95 ms
of full dependency-ordered semantic analysis; generic IR construction still
takes 75.4 ms. The experiment therefore rejects shallow-interface creation as
the dominant startup root cause. The AST-only implementation was reverted
after measurement. Its exact measurements and limits are in the
[scoreboard A/B record](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md#c-source-graph-temporary-interface-ab-2026-10-01).

## Alternatives considered

| Alternative | Evidence or cost | Decision |
| --- | --- | --- |
| Keep generic IR and optimize individual lowering passes | Does not remove the measured duplicate representation boundary; no cost breakdown currently shows a specific pass as dominant. | Do not select without new attribution. |
| Build generic IR only for reachable functions | Ten interleaved pairs showed no stable end-to-end startup improvement. | Rejected as a performance solution. |
| Promote source interfaces in parallel | One-worker and four-worker intervals overlapped; implementation was removed. | Rejected as a performance solution. |
| Emit canonical checked CFG from the semantically checked source representation | Targets the currently diagnosed 18–19 ms generic-IR phase while preserving full static checking; implementation complexity and coverage are substantial. | Prototype as the next C++ pipeline design. |

The direction follows a general compiler principle rather than copying one
language's pipeline. Go's compiler has discussed direct SSA generation as a way
to avoid repeated AST rewrite work, while V8 separates interpreter-ready
lowering from later optimization. These mechanisms motivate measuring and
owning a single checked execution representation; neither establishes that a
VJ implementation will be faster. See [Go issue #17728](https://github.com/golang/go/issues/17728),
[V8's pipeline overview](https://github.com/v8/v8/blob/main/docs/overview.md),
and [V8 background compilation](https://v8.dev/blog/background-compilation).

## Invariants

1. The entry point's complete transitive static-import graph is parsed and
   statically checked, including uncalled function bodies, before execution.
2. Each source function and closure has one stable identity for the lifetime
   of a program instance; lowering and backend selection cannot renumber it.
3. The checked representation records all data needed for correct calls,
   closures, host bindings, exceptions, async suspension, and GC roots.
4. Control-flow joins and suspension points preserve edge-specific values and
   live values. No backend may infer missing liveness from runtime behavior.
5. Diagnostics retain the same source location, error category, and rejection
   behavior as the current complete-check path.
6. The five C++ strategies receive equivalent checked-program semantics and
   execute through their ordinary product paths.
7. No benchmark-only cache, prepared route, reduced checking mode, or alternate
   selector is part of the proposed design.

## Prototype sequence

1. Add a design-level inventory of semantic facts currently consumed by
   `cpp_checked_scalar_lowering` and generic IR, grouped by expressions,
   statements, closures, host calls, errors, and suspension.
2. Define the canonical checked-program data model and ownership/lifetime
   rules. Identify which facts are already available from semantic analysis
   and which are not.
3. Implement lowering for a representative slice that covers all three
   VJBlog benchmark routes and their transitive dependencies. Keep the full
   graph semantically checked. Do not claim whole-language replacement from a
   subset prototype.
4. Compare diagnostics, checked-program structure, route responses, and
   ordinary startup against the current pipeline. Include the five C++ build
   strategies; Rust sources and Cargo configuration are outside this work.
5. Expand coverage by semantic feature and test failures before broadening the
   ordinary product path. Remove the generic IR owner only when no production
   C++ path depends on it and the replacement passes the required parity gates.

## Acceptance and falsification

The first experiment succeeds only if all of the following hold:

- Full static checking remains enabled and negative cases in uncalled bodies
  fail before program entry.
- The prototype produces equivalent checked behavior and source diagnostics
  for its declared feature set.
- Every response in the ordinary three-route VJBlog contract matches status,
  body, and required headers for all five C++ strategies.
- Ten or more counterbalanced, uninstrumented ordinary cold-source pairs show
  a reduction in first-valid-response time whose interval excludes no change;
  report absolute timings, interval, and Node-relative ratio.
- Sustained throughput, p95, CPU per valid response, and RSS are reported in
  the same run family so startup movement is not presented as an overall win.

If direct checked-program construction merely relocates work, increases the
end-to-end startup interval, or requires semantic shortcuts, stop and revise
the ownership hypothesis. The source-interface and request-path investigations
remain open, and this proposal does not declare a performance target met.

## Imported-owner attribution and revised migration order

Three ordinary source-lane VJBlog diagnostic runs isolated a repeated operation:
`ir_resolve_imported_function_module` executed 3,002 times per run and consumed
26.055, 26.086, and 27.061 ms of instrumented self time. This is diagnostic
attribution, not an uninstrumented startup improvement. Nested inclusive times
must not be added together. Type retention scanned 464,801 entries but cost
approximately 0.22 ms in a separate nanosecond diagnostic; checked-type
conversion cost less than 0.4 ms in each dissected run. Neither currently
explains the dominant IR cost.

Source inspection identifies the ownership defect: IR retrieves an imported
symbol's defining module through `module_loader_resolve_imported_symbol_owner`,
which resolves a path and enters module loading again. Its implementation-map
lookup also calls `module_cache_key`, which calls `realpath` on POSIX. Even APIs
named `get_cached` and `get_semantic_ready_module` normalize paths before table
lookup. The graph has already resolved import identity during complete semantic
checking, but that fact is not exposed as a stable lowering input.

The next replacement boundary is therefore semantic binding to lowering:

1. The compilation session owns module and definition identities. Resolve
   filesystem paths while discovering the source graph, then publish identities.
2. Import binding records the actual defining owner, including re-export chains;
   namespace containers and defining owners are separate facts.
3. Function and closure references consume the bound definition identity. They
   must not invoke filesystem resolution, module loading, or semantic inference.
4. Interface declarations and executable source bodies share definition identity;
   body hydration changes body availability, never the definition's owner.
5. Synthetic member references and symbol copies preserve the same identity.
   Missing identity is a compiler invariant violation, not permission to reopen
   files during lowering.

This follows the separation illustrated by Rust's HIR `DefId` and `BodyId`:
references identify definitions and bodies through compiler-owned tables rather
than repeating source lookup. See the [official HIR guide](https://rustc-dev-guide.rust-lang.org/hir.html).
V8's [lazy parsing design](https://v8.dev/blog/preparser) separately illustrates
why declaration/capture information and executable body generation need distinct
ownership. VJ must retain complete static checking; copying V8's validation
boundary would change the selected language contract.

Acceptance requires tests for direct imports, re-exports, namespace members,
module siblings, cyclic graphs, and interface/source body ownership, followed by
ordinary product correctness and uninstrumented paired startup measurements.
The experiment must cover the five C++ strategies. A measured 26 ms operation
is not a guaranteed 26 ms end-to-end gain and cannot explain the entire startup
or request-path gap by itself. At the time of attribution no implementation or
improvement had been validated. The subsequent bound-owner implementation and
controlled startup result are recorded in the
[implementation result](vj-cpp-bound-definition-owner-result-2026-10-01.md).

Raw diagnostic data: [owner attribution](../plan/evidence/cpp-ir-owner-attribution-2026-10-01.jsonl).
The temporary instrumentation is retained as an
[explicit diagnostic patch](../plan/evidence/cpp-ir-owner-attribution-instrumentation-2026-10-01.patch)
and has been removed from production source before further comparisons.

## Lowering transaction ownership cleanup (2026-10-02)

The value-pointer and block-pointer numbering maps now belong to the local
`CheckedScalarProgram::lower_function` transaction. Previously every returned
function retained both maps as members, although all consumers were inside
that transaction. Returned execution tables retain numeric identities and
owned arrays; no map reference or iterator escapes. This change removes
compiler-only identity tables from the executable owner and does not remove
the generic IR producer, conversion traversal, or complete semantic checking.
Scoped C++ review found no escaping references. The guarded Debug command
`test-cpp-frontend -Dcpp-solution=cpp-typed-slot-interpreter -Doptimize=Debug`
passed and printed `C++ checked type graph tests passed`. This confirms the
linked frontend build and its existing checks, not full application acceptance
or five-backend parity. No startup, throughput, or memory improvement is claimed.

The next producer boundary must construct these owned numeric tables directly
from checked source facts. Moving compiler maps out of the owner is only an
ownership prerequisite, not completion of that producer. The five existing
C++ backend flags remain the comparison scope. Rust sources are untouched.

## IR-independent function table owner (2026-10-02)

`CheckedFunctionTables` now owns numeric parameter, block, instruction, phi,
and call-argument arrays independently of generic IR headers or source
identities. The existing C++ lowering owner uses these same tables. A future
direct producer can construct the tables without building `IRFunction`; that
producer is not implemented yet. Program-wide type, host, global, and capture
ownership still require migration before the ordinary handoff can be removed.

Views borrow the table owner and are regenerated after copy, move, or mutation.
Producer ABI limits and backend validation remain required. The owner does
not skip semantic checks or validate arbitrary supplied tables by itself.
Scoped C++ review approved the migration. The frontend test now covers all
five array pointers/counts, independent copy storage, move, instruction-vector
growth, and the lazy-function sentinel. Its build target explicitly includes
the C++ engine and shared ABI headers; two build attempts exposed those
missing include roots and both were repaired in the target's dependency
configuration. The guarded typed-slot Debug frontend test then passed, including
the new table-owner assertions. No benchmark improvement or five-backend acceptance is claimed.

## Direct checked-expression generation implemented (2026-10-02)

`CheckedExpressionCfg` is the first source producer component that creates
`CheckedFunctionTables` without constructing or traversing generic IR. It
consumes checked expression types and stable checked parameter bindings.
Supported operations are int/bool constants and parameters, grouping, integer
addition/subtraction/multiplication/negation, integer less-than, int/bool
equality, boolean negation, and nested conditional expressions. Conditional
phis identify each branch's actual exit after nested generation. Missing
identity, incompatible types, nullable types, unsupported syntax, excessive
expression depth, and ABI table overflow reject explicitly. Producer-local
binding maps disappear on return; output retains no AST, Symbol, or Type pointer.

The guarded typed-slot Debug frontend test passed. A parsed and fully checked
function expression with nested conditional branches produced seven blocks and
four phi inputs. After the semantic analyzer, type context, and AST arena were
destroyed, the typed-slot backend compiled these tables and executed six
parameter combinations with the expected results. Duplicate parameter identity
was rejected. Scoped C++ review approved the implementation after correcting
the phi-capacity check to run after nested branch generation. The frontend
test explicitly owns its typed-slot/value-store/program-instance dependencies.

This is correctness evidence for the initial expression component, not a
performance result, a complete function compiler, or ordinary product
integration. Local declarations and mutation, statement control flow, calls,
closures, host services, aggregate types, async, globals, and program-wide
identity/type ownership remain before the old product producer can be removed.
Unsupported constructs do not fall back inside this component. No product
selector, source-lane bypass, cache, or benchmark-only fast path was added.
Five-strategy ordinary-app correctness and performance comparison are pending.
Rust sources and Cargo configuration were not modified.

## Direct scalar function bodies implemented (2026-10-02)

The direct producer now accepts a checked synchronous scalar function signature
and lowers block statements, initialized local declarations, expression
statements, empty statements, scalar returns, local reads, and simple mutable
local assignments. Parameter and local slots are keyed by checked declaration
identity. Same-name declarations in nested scopes do not overwrite the outer
identity. Unsupported statement forms reject; calls, loops, statement branches,
closures, async, aggregates, globals, and ordinary product integration remain
incomplete. Complete semantic validation is a required input contract, not
performed by this producer.

The guarded typed-slot Debug frontend test passed after a newly exposed runtime
defect was repaired. The single-function execution interface accepted the ABI's
`UINT32_MAX` local-only parameter value but indexed the value array with that
sentinel. LLDB located the invalid write in argument decoding. The interface
now decodes to temporary storage, initializes a value destination only when
present, initializes an available local destination, and rejects invalid
local-only destinations. Existing value-only single-function descriptors remain
supported. Program-level parameter initialization already handled the sentinel.

The new function test checks mutable local assignment, a nested same-name
binding, a conditional assignment value, and return over six input combinations.
It destroys the entire checking/source session before backend compilation and
execution. The preceding expression/table tests also passed. Scoped C++ review
approved both the source producer and sentinel fix. These are focused correctness
results, not all-language or five-strategy application acceptance. No startup
or throughput improvement is claimed. Rust remains untouched.

## Direct statement and short-circuit control flow implemented (2026-10-02)

The direct C++ producer now lowers boolean `if` statements, `while` loops,
`break`, and `continue`. A per-producer loop stack selects the innermost
loop's header or exit. Termination is tracked per generated path rather than
with a whole-function return flag. If both branches terminate, no empty merge
is emitted; otherwise only fallthrough exits connect to the merge. Loop
conditions can themselves create conditional-expression blocks. The branch
uses the condition's actual exit, while continue re-enters the original header
to evaluate the condition again.

Boolean AND/OR lower to conditional evaluate/skip edges and a merge phi, not
eager binary evaluation. The phi records the actual RHS exit and the original
dominating LHS value on the skipped edge. Capacity is checked after recursive
RHS generation before appending phi inputs.

Guarded typed-slot Debug `test-cpp-frontend` passed. A fully parsed/checked
function exercised early return, a ternary loop condition, nested loops, break
and continue at both loop depths, mutable local updates, and final returns
from both branches. Seven inputs returned the expected results after source
session destruction. A second function placed assignments on the right of
AND/OR; both boolean inputs preserved the expected short-circuit effects
and returned Boolean values, which contributed to the asserted numeric result.
Existing direct-expression, local-function, table-owner, and frontend checks
also passed. Scoped C++ review approved statement control flow and short-circuit lowering. These are focused correctness results, not throughput or
startup benchmarks. Ordinary source-command integration, complete application
coverage, calls/closures/host services/async/aggregate ownership, and five
backend comparison remain pending. Rust is unchanged.

## Direct scalar calls and program ownership implemented (2026-10-02)

`CheckedSourceProgram` assigns numeric function identities to all supplied
checked declarations before generating any body. The compilation transaction's
symbol map disappears on return. The owner retains only function execution
tables and refreshable ABI views. Input declarations must belong to a complete
checked source graph; this component neither loads modules nor performs static
validation. Missing call targets and duplicate identities reject.

Direct calls consume the checker-selected target and signature, require the
supported synchronous scalar contract, lower arguments left-to-right, then
append the outer contiguous argument range after nested calls have completed
generation. Function identity and direct-call instructions use the same stable
target number. No generic IR object or spelling lookup is created.

Guarded typed-slot Debug frontend checks passed. The new program includes
forward calls, recursive factorial, nested argument calls, and side-effecting
argument assignments. Four inputs returned 10, 13, 45, and 747 respectively
after source-session destruction and owner copy/move. Incomplete graphs and
duplicate function identities were rejected. The first backend validation
caught a missing target number in the emitted function-identity instruction;
the producer was corrected and the complete focused suite reran successfully.
Scoped C++ review approved the call and program boundaries.

The accumulated direct tests execute 25 input cases across expression, local,
control-flow, short-circuit, and program components. These counts are focused
correctness coverage, not benchmark work. [Stage evidence and source hashes](../plan/evidence/cpp-direct-source-scalar-2026-10-02.json). Ordinary application
integration and five-strategy performance results remain pending. Host calls,
closures, async, aggregate/type ownership, globals and module-wide initialization
remain required before deleting the old product producer. Rust is untouched.

## Direct scalar host-call boundary implemented (2026-10-02)

The source producer now reads compiler-published host identity from the
checked callable declaration and validates its scalar signature against the
shared compiler host registry. Source names do not grant host identity.
Unknown nonzero identities, mismatching parameter counts/types, and unsupported
result contracts reject. Supported scalar hosts use `HostFunctionId` plus
`CallHost`, preserving the runtime's Function-typed identity check. Module,
ordinal, and result identity come from the registry; arguments retain ordinary
left-to-right generation and contiguous ranges. Source locations currently
record module zero and the call's point offset; complete module/span ownership
is still required before product integration.

A fully parsed/checked clock-owner source function conditionally invoked two
compiler hosts. After source-session destruction, a controlled callback
validated module/ordinal/result identities, source point, invocation order,
and absence of calls on the false branch. Both inputs returned expected
results; tampering with a host's compiler identity caused generation to reject.
The first backend check rejected a missing Function-typed host identity operand;
the producer was fixed to emit `HostFunctionId` before `CallHost`, and guarded
typed-slot Debug frontend tests passed. Scoped C++ review approved the contract
and corrected operand shape.

Accumulated direct execution coverage is now 27 input cases. The clock callback
is synthetic correctness evidence, not real clock I/O, application acceptance,
or a performance benchmark. Aggregate, string, nullable, Task, and other host
contracts remain unimplemented in this producer. Ordinary product integration
and five-strategy application/performance acceptance remain pending. Rust is
unchanged. Updated hashes and limits are retained in the stage evidence.

## Direct string constants and value ownership implemented (2026-10-02)

`CheckedSourceProgram` now owns a unique `ValueStore` and its immutable constant
root vector. It is explicitly move-only: copying numeric execution tables does
not authorize copying a program with store-local handles. This supersedes the
earlier source-program copy experiment; table-owner copy coverage remains.
Source string literals are copied into the store during generation and emitted
as String-typed constant handles. Parameters, locals, assignments, conditionals,
direct calls, returns and primitive string host signatures use the same string
slot contract. String equality is not implemented in this component and cannot
accidentally emit Boolean equality. Consumers must combine the published
constant roots with active execution roots when collecting this store.

The guarded typed-slot Debug frontend test passed. A checked string-owner source
function called another string-returning function, then real StringRuntime
concat, contains and byte-length operations through the standard host callback.
After source-session destruction and owner movement, constant roots survived a
pre-execution collection. Every host boundary forced collection using constant
and active roots. Empty, ASCII and a three-byte UTF-8 input all returned the
expected byte length; each input exercised three collections. The frontend test
now compiles its Unicode dependency explicitly; a missing link dependency was
repaired rather than replacing real string execution with a stub. Scoped C++
review approved string/store ownership and signature handling.

Accumulated direct execution coverage is 30 input cases. This is focused
correctness evidence, not a benchmark or ordinary application integration.
Aggregate layouts, closures, async, nullable/type graphs, full host coverage,
globals, module diagnostics and product handoff remain incomplete. Five C++
strategy application/performance acceptance is still pending. Rust and Cargo
were not changed. Updated hashes are in the stage evidence.

## Direct semantic type ownership (2026-10-02)

The direct source program now owns a checked type graph captured from semantic function signatures without constructing generic IR type objects. Capture preserves guarded recursive alias edges, nullable edges, structural equivalence, and nominal record identity. Records and arrays bind directly to the existing aggregate layout owner. Borrowed source type pointers are transaction-local; graph strings and edges are owned.

The focused Debug frontend suite passed. Manual graph cases cover recursive aliases, structural arrays, source destruction, and record/array layout binding. Unguarded alias cycles and semantic enums are explicitly rejected; enum tags and payloads must be implemented before acceptance. Aggregate expression lowering remains incomplete. Existing IR type-kind enum labels are still shared metadata, so this is not yet complete header-level separation.

This component is not integrated into ordinary `vj run`. It establishes correctness and ownership only; no startup or throughput improvement is claimed.

### Unit enum capture

Direct semantic type capture now publishes unit enums as owned variant nodes with declaration-order tags and VOID payload edges. The aggregate owner binds these as payloadless alternatives. The temporary semantic VOID type is removed from the exported source-identity map. Incomplete or generic enum metadata is rejected. Payload enums remain unsupported until semantic analysis publishes resolved payload types; the new producer must not resolve payload syntax again. The focused Debug frontend suite passed after review corrections. Ordinary product integration and performance remain unverified.

### Checked enum constructor signatures

Semantic enum constructor publication now retains its resolved constructor signatures in an arena-owned table on the nominal semantic type, in declaration order. The direct type producer consumes this table for single tuple payload types instead of resolving AST type syntax again. A parsed single-int-payload enum checks publication, and direct graph cases bind unit and single scalar alternatives. Compound and generic payloads remain unsupported. The focused Debug frontend suite passed. No ordinary application or performance result is implied.

### Compound enum payload graphs

Direct capture now creates owned record nodes for multi-parameter tuple and named-field enum payloads, using the semantic constructor signature for every field type. Tuple field names preserve positional order; named fields copy declaration names. Synthetic records participate in the same numeric graph and recursive edge discovery without retaining source pointers or constructing IR objects. Focused tests bind tuple and named payload layouts, including an array recursively referencing the enum owner. Generic payloads and aggregate expression execution remain incomplete. The focused Debug frontend suite passed; no application benchmark was run for this stage.

### Program-owned aggregate layout discovery

Before body emission, the direct program discovers inferred expression types in all supplied checked function bodies using the existing AST visitor. Function signatures and body types enter the same owned graph. Aggregate layout binding occurs once against the program-owned ValueStore; the layout mapping moves with the graph and the stable value owner. The focused Debug frontend suite passed. Aggregate instruction emission remains incomplete, and this ownership step does not establish ordinary-product performance.

### Direct record construction and member reads

The direct producer now emits numeric runtime helper identities for record construction and member reads. It evaluates initializer expressions in source order, then arranges their values in declared field order. Layout identities come from the program binding transaction; source maps do not escape emission. Declared field and checked expression types must agree.

Three integer inputs execute against the real C++ RecordRuntime after checking-session destruction and program movement. Two negative cases reject mismatched initializer/member metadata. The focused Debug frontend suite passed. Record host GC, aggregate locals/copies/writes, arrays, full application integration and five-backend performance remain incomplete.

### Direct array construction and index reads

The direct producer now emits ArrayRuntime construction and read helpers from bound semantic array layouts. Elements evaluate in source order; reads evaluate the array before the index. Fixed extents and element/index/result types are checked. Aggregate helper emission uses explicit module and operation identities. Three inputs passed real-runtime execution after source-session destruction and program movement. The scoped review found and corrected a record-versus-array union guard. The focused Debug frontend suite passed. Copy/write semantics, aggregate locals, GC boundary coverage and ordinary product integration remain incomplete; no performance result is claimed.

### Aggregate helper root-publication verification

The record/array test callback now forces collection before every real runtime operation. Roots consist only of program constants and the active roots published by the typed-slot executor; the callback does not add arguments. Arena identity is checked. Record, array, and nested record-in-array/index/member executions pass for three inputs each after source teardown and program movement. The scoped review approved this evidence boundary. These tests cover the current synchronous helper path, not async spills, aggregate locals/copy/write, all backends, or ordinary product execution. The focused Debug frontend suite passed; no benchmark was run.

### Aggregate local storage and assignment

Direct record/array locals now use bound HANDLE slots. Initialization and assignment evaluate the source, call the appropriate checked-layout Copy helper, then store the returned handle. Assignment expressions preserve the evaluated RHS value. Local and initializer types must agree.

Three mixed record/array input cases pass under forced collection at every helper boundary, after source teardown. The fixture also asserts six emitted Copy calls. Reassignment preserves saved values; mutation isolation is not yet established because member/index writes remain unsupported. The focused Debug frontend suite passed and the scoped review approved storage/copy ownership. Aggregate parameters/results, mutations and ordinary product integration remain incomplete; this is not performance evidence.

### Direct aggregate writes and mutation isolation

The direct producer now supports record-field and array-element assignment rooted in a mutable checked local. It evaluates receiver, index, and RHS in order, validates declared types and layout, emits a void runtime Write with the absent-result sentinel, and returns the RHS assignment value. Nested lvalue paths remain rejected until explicit writeback ownership exists.

The mixed fixture copies saved record/array values back into mutable locals, mutates their field/element, and verifies saved values remain unchanged for three inputs. Eight Copy calls are asserted. Every host boundary forces collection using only published roots. The focused Debug frontend suite passed. Aggregate parameters/results, nested writes and ordinary product integration remain incomplete; no new performance result is claimed.

### Aggregate function boundaries

Direct synchronous functions now accept bound record/array HANDLE parameters and results. Parameters are copied in the entry prologue after argument slots are initialized; aggregate returns copy before the terminator. Direct call parameter and result types must agree with checked source signatures. Completion-type pointers are transaction-only.

Three inputs pass a two-function record/array scenario under forced host collection after source teardown. The callee edits local copies and returns a record; caller originals remain unchanged. This exercises actual handle calls and aggregate return lifetime, but does not independently prove parameter-copy necessity because the callee also copies parameters into mutable locals. The focused Debug frontend suite passed. Nested writes, generic/closure/async coverage and ordinary product integration remain incomplete. No performance measurement is claimed.

### Aggregate conditional expressions

Ternary branch validation now uses complete checked type equality rather than only scalar slot categories. Bound record/array handles can therefore merge through the existing branch-exit phi representation without erasing aggregate type distinctions. Three array-call/return inputs cover both branches under forced collection after source teardown, and a mismatched branch metadata case rejects. The focused Debug frontend suite passed and the scoped review approved phi/type ownership. Ordinary product integration, nested writes, closures and async remain incomplete; no new performance result is claimed.

### Void function completion

The direct source producer now supports synchronous void functions, bare returns, implicit fallthrough returns and discarded direct calls. Void calls and terminators use the absent-result sentinel instead of allocating an SSA value. Void parameter/local storage and ternary values reject to prevent sentinel use as an operand. Scoped review identified these consumer guards; they were corrected before the final passing Debug frontend run.

Three inputs cover early return and fallthrough while passing an aggregate parameter and forcing host collection. Ordinary `vj run` still enters through generic IR; the direct producer remains unintegrated. These focused cases establish correctness only, not startup or throughput improvement.

### Checked capture identities

AST capture entries now retain the Symbol identity selected by semantic capture analysis. The identity is borrowed from the checking session and must become a numeric environment entry during direct closure emission. AST cloning clears this identity along with the checked lexical scope. A parsed parameter capture matches both its defining parameter and checked body reference; clone clearing is verified. The focused Debug frontend suite passed. Legacy capture collection still uses names, so this publication step does not establish correct shadowing or direct closure execution.

### Capture ownership after complete body checking

The complete lambda checker now clears stale capture descriptors and derives its authoritative capture table after checking the body. Resolved identifier Symbol identities determine capture membership through enclosing-scope ancestry; identity deduplication replaces spelling as the final owner criterion. The table is arena-owned and source-session borrowed. Parsed tests verify a real enclosing parameter capture, exclusion of a shadowing lambda-local declaration, and clone clearing. The focused Debug frontend suite passed. The preliminary legacy semantic inference collector still exists; this stage does not claim its deletion or direct closure execution.

### Removal of preliminary name-based capture ownership

The legacy CaptureCollector and its recursive name-based traversal, preliminary semantic-inference invocation, public declaration and interop wrapper have been removed. Complete body checking now owns capture publication. Repository source search finds no remaining references to the retired collector/API. The focused C++ frontend suite passed, and the dedicated lambda semantic suite passed 47/47 tests, including capture, nested binding, invalidation and uncalled-body checking. Direct closure execution and ordinary product integration remain incomplete.

### Removal of IR capture reconstruction

IR lambda translation now consumes the authoritative semantic capture table directly. The effective-capture reconstruction block and its dead lexical/nested traversals are removed. Missing checked scope or capture storage rejects instead of silently synthesizing a capture-free closure. The checked capture/shadow fixture successfully builds IR after this guard. The frontend suite passed after the final edits; IR Builder tests passed 44/44 for reconstruction removal before the final guard. Review confirmed transitive ancestor captures are supplied by complete checking. Capture type/value transport still uses names and remains a separate identity migration task. Direct closure execution and ordinary direct-source integration remain incomplete; no performance claim is made.

### Checked capture type consumption

IR capture type conversion now consumes the exact checked declaration identity. Outer parameter/capture/alloca name scans and guessed primitive fallbacks are removed. Missing declaration/type or failed type conversion rejects. Existing object-literal representation handling is unchanged. Positive checked closure construction and missing-identity rejection pass in the frontend suite. Scoped review approved the identity/type ownership and requested the conversion-result guard, which was added before the final passing run. Capture value transport still uses names; direct closure execution and ordinary direct-source integration remain incomplete. No performance result is claimed.

### Checked lambda signature consumption

IR lambda translation now converts the complete checked function signature directly instead of resolving parameter type syntax again or guessing i64 defaults. It requires matching arity, return type, parameter storage and every parameter type. The shared converter preserves variadic/contextual metadata. Positive checked closure construction and missing-signature rejection pass in the frontend suite. Review requested explicit metadata guards, which were added before the final passing run. Capture value-to-slot transport still requires an identity/owner migration; this stage does not claim that work or ordinary direct-source integration is complete.

### Lambda binding scope ownership

Lambda parameter storage now uses the exact checked parameter declaration identity and requires that identity before lowering. Lambda body bindings have a function-local watermark: lowering frees owned local names and restores both append-only maps before collecting enclosing captures. This prevents nested function bindings from leaking into outer name-based transport. The focused Debug frontend suite passed; scoped read-only C++ review found no blocking issue. Capture value transport still requires migration to identity-based environment entries. Direct closure execution and ordinary direct-source integration remain incomplete; no performance result is claimed.

### Identity-based capture transport

Capture reads, assignment and increment/decrement writes now match checked declaration identities in session-owned function capture tables. Closure construction accepts declaration storage only from its current enclosing function (or a global); otherwise it loads the exact enclosing capture index. Name scans and unresolved zero placeholders are removed. Borrowed semantic pointers do not enter emitted IR metadata.

A nested-only ancestor-use fixture with a same-name lambda parameter verifies two environment loads and no shadow capture. It exposed missing checked-signature publication for noncontextual lambdas; the complete checker now publishes the signature it returns. Scoped C++ review approved publication and identity transport, and its fixture ownership finding was repaired. Final frontend validation passed and the lambda semantic suite passed 47/47. This validates IR construction, not closure execution or ordinary direct-source integration. No startup or throughput result is claimed.

### Direct closure environment boundary (implementation in progress)

The source producer will lower named functions and lambda bodies through one body owner. Explicit parameters occupy the initial local slots; checked captures occupy subsequent slots in checker order and are not user arguments. MAKE_CLOSURE descriptors map enclosing slots to those target slots, using value mode for immutable captures and shared-cell mode for mutable captures. The existing backend owns environment initialization, shared-cell lifetime and GC tracing. Semantic pointers remain transaction-only; emitted tables retain numeric slots and function IDs. Nested forwarding must preserve the same shared cell. Missing identities, unsupported types and inconsistent layouts reject before execution. Acceptance requires nested, shadowed, escaping and mutable captures under real collection, then ordinary-product application parity before performance claims.

### Direct lambda body lowering prerequisite

The shared function-body producer now accepts checked lambda bodies through a transaction-local wrapper. Explicit parameters remain user arguments; captures receive subsequent hidden local slots in checker order. Each hidden slot declares its type with a load, including slots needed only by nested code. Function values use the existing function scalar category. Missing capture identities and duplicate/unsupported capture bindings reject. Returned execution tables retain no wrapper or semantic pointers.

Parsed expression-capture and shadowing block fixtures lower successfully, and missing identity rejects. Final Debug frontend validation passed; scoped C++ review found no blocking issue. This is a body-lowering prerequisite only: program MAKE_CLOSURE emission, environment initialization, shared mutation, escaping lifetime and direct closure execution are not yet verified. Ordinary product integration and performance conclusions remain outstanding.

### Direct closure program execution

The direct program owner now discovers lambda bodies, assigns numeric code identities after named functions, and owns capture descriptors. MAKE_CLOSURE maps enclosing local slots to hidden destination slots; mutable captures select shared-cell mode. Checked indirect calls evaluate callee before arguments and retain the checked signature contract. Closure-bearing consumers must acquire closure_view() and use V2 backend compilation. No semantic pointer survives lowering.

Twelve executions cover immutable capture, nested value forwarding, repeated mutable updates and nested shared-cell forwarding across negative, zero and positive inputs, after source arena destruction and program movement. Final Debug frontend validation passed. Scoped C++ review found no blocking issue and identified remaining coverage: escaping closures and heap captures under forced collection. Those gates, full async/host coverage, ordinary product integration and five-backend performance verification remain incomplete. No startup or throughput improvement is claimed.

### Escaping closure and heap-retention acceptance

The direct closure fixture now covers nine scenarios and twenty-seven executions after checking-session destruction and owner movement. Added cases return immutable and mutable closures from a completed function, return a nested factory whose sibling closures share one escaped cell, and retain an array through either a closure or a closure capturing another closure. An unrelated array allocation forces real collection after the factory has returned, before invocation. The callback supplies only backend-published roots and program constants, with no manual capture roots.

Final Debug frontend validation passed. Scoped C++ review approved the escaping/shared-cell expectations and array GC evidence. This establishes focused typed-slot lifecycle evidence only; cancellation, asynchronous closure execution, broader aggregate semantics, ordinary-product integration and five-backend equivalent application measurements remain outstanding. No startup or throughput improvement is claimed.

### Named function value transport

The direct identifier producer now emits program-owned FUNCTION_ID values for exact checked named-function declarations with matching checked types. The same numeric identity table serves direct calls and first-class callback values. Missing functions in the checked program reject; host callable values explicitly reject until indirect host-call dispatch has a complete contract.

Six added executions pass callback values through parameters/results and through an escaping lambda after source teardown and movement. Removing the callback declaration from the program graph rejects both scenarios. Final Debug frontend validation passed; scoped C++ review found no issue. Total closure/callable fixture execution count is thirty-three. Ordinary product integration, full host/async coverage and five-backend equivalent application measurements remain incomplete. No performance result is claimed.

### Common host invocation boundary

Typed-slot direct and indirect host dispatch now share one invocation implementation for argument ABI encoding, active GC roots, host callback, result decoding and failure diagnostics. Indirect host identities occupy the untagged domain; emitted host modules must remain below 2^30 to avoid program/closure/shared-cell identity collisions. The source producer validates callable host signatures against compiler contracts and publishes primitive indirect result identities. Missing completion identity or runtime callback rejects. Compound host result identities require further type-owner integration.

Two controlled-clock executions verify host values passed through a function parameter and lambda, conditional omission, call order, and source-session teardown. A missing runtime callback fails with the original diagnostic. Final Debug frontend validation passed; scoped review found no blocking issue. Clock callbacks are controlled ABI evidence, not real host-I/O performance. Indirect String collection, async suspension, compound host completion, ordinary integration and five-backend equivalent application measurement remain outstanding. No performance claim is made.

### Host-only indirect signatures and string GC

A real StringRuntime fixture exposed an incorrect validation prerequisite: indirect calls required a compatible program function even when their target was a host callable. The validator now recognizes an explicit host completion identity and independently checks every argument value ID. Program functions retain runtime signature checks; the common host callback and result decoder validate actual host invocations. Removing the host completion identity from a host-only signature rejects.

Three inputs (empty, ASCII and UTF-8) pass indirect concat through a callback parameter, indirect contains, and indirect byte length through a lambda capturing the string and callable. Every host boundary forces collection using backend roots plus constants only, after source-session teardown and program movement. Final Debug frontend validation passed; scoped review found no blocker. This is correctness/GC evidence, not host-I/O performance. Async suspension, compound host completion, ordinary product integration and five-backend application benchmarks remain incomplete.

### Canonical declaration ownership for aliases

The direct program owner now assigns one code identity per exact checked AST declaration. Distinct symbols referring to that declaration share the identity only when their checked signatures agree. Duplicate symbol inputs still reject, and unrelated declarations remain distinct even if names match. Named body lowering, source type discovery and nested lambda discovery run once per canonical declaration. These pointer maps are transaction-only; output retains numeric IDs.

Two alias-entry executions pass with unchanged program function counts; mismatched alias signatures reject. Final Debug frontend validation passed and scoped C++ review found no blocking issue. This proves table ownership, not real module-loader integration: the caller still supplies the function graph explicitly. Automatic discovery from the fully checked module session and ordinary product integration remain required before application measurements.

### Checked-session function discovery

The direct program owner now discovers global source functions and overload chains from supplied semantic sessions. It requires completed successful analysis, completed type resolution and validation, and no deferred function bodies. The historical semantic_body_checked flag is deliberately not used as a whole-session proof because normal full analysis does not publish it. All sessions are validated before discovery; imported functions require a source declaration and a defining analyzer within that validated set. Missing definition ownership rejects. Declaration aliases then share canonical numeric IDs as before.

The existing thirty-three closure/callback executions now enter through session discovery. Incomplete analysis, deferred mode, skipped validation and ownerless imported-function negatives reject. Final Debug frontend validation passed; scoped review approved the import-ownership correction. Real module-loader traversal, nested named declaration discovery, globals/initializers and ordinary product integration remain incomplete. Sorting is diagnostic source order; tied synthetic locations do not yet guarantee deterministic serialized IDs. No performance result is claimed.

### Entry-reachable checked module graph

The direct source owner can now discover sessions from an entry analyzer through source import declarations, namespace/definition owners and module dependency edges. Import, namespace and dependency views resolve through the loader canonical definition-owner API, preserving source implementation precedence over cached interfaces. Discovery does not load or reparse sources. Pointer sets bound repeated traversal; all discovered sessions pass the complete-check gates before lowering. Interface-only/deferred/missing source owners and unsupported global/top-level initialization reject.

A real three-layer relative-import fixture discovers three canonical function bodies and passes three executions after the full analyzer/arena graph is destroyed and the program moved. An incomplete dependency session rejects. Final Debug frontend validation passed. Scoped review identified primary-cache and namespace-view ownership mistakes; all three edge classes now normalize to definition owners. Interface/source-split and namespace execution are not yet acceptance-tested. Globals, initializers, nested named declarations, full host/async coverage and ordinary product integration remain incomplete. No performance improvement is claimed.

### Checked namespace callable identities

Namespace fixtures exposed two ownership gaps: runtime type discovery included compile-time module placeholder types, and qualified function members did not publish their declaration identity. The complete member checker now clears and publishes the borrowed member binding, and its namespace path clears and publishes the exact module-object identifier binding. Cloning clears borrowed member identity. Direct runtime type discovery excludes only identifiers proven to be module symbols; executable module-value uses still reject. Named identifiers and bound members share callable-value lowering.

Six executions cover real namespace direct calls and callbacks after source teardown and program movement. Module/member binding publication and clone clearing are asserted; missing member identity rejects. Final Debug frontend validation passed; scoped review approved the namespace publication correction. Namespace overload selection, reexport/interface-source split acceptance, global initialization and ordinary product integration remain incomplete. No performance improvement is claimed.

### Direct checked global storage instructions

The expression producer accepts a transaction-borrowed map from exact checked
Symbol identities to numeric program-instance slots. Reads and mutable assignments
emit the existing global-storage instructions; aggregate assignment retains the
producer's value-copy rule. Source names do not select storage. Global storage
is authoritative for both reads and writes even when lambda capture metadata
contains the same symbol; a capture snapshot must not become a second owner.

The guarded Debug frontend acceptance covers three integer inputs and a checked
lambda mutation with deliberately overlapping capture metadata, after source
owners have been destroyed. A missing identity rejects. This establishes
instruction production only: program-level global discovery, dependency-ordered
initialization, exclusion of global bindings from closure transport, and ordinary
product integration remain pending. No startup or throughput result is claimed.

### Program-owned source global initialization

For one fully checked source session, declaration-order discovery now supplies
exact global Symbol identities to direct lowering. The program owns numeric
uninitialized global slots and initializer function IDs. Each initializer
evaluates its checked expression, copies aggregate values using the existing
value rule, stores into its slot, and returns void. Immutable declarations may
be initialized without enabling later mutable assignment. Initializer functions
follow named and lambda functions, preserving their existing target IDs.

Global bindings no longer travel through closure capture descriptors. Remaining
captures retain their original destination indices, so source capture ordering
does not change. A constant-to-mutable dependency fixture executes three inputs
after source teardown and owner movement. Guarded Debug frontend acceptance
passed; scoped C++ review found no blocking issue.

This does not establish graph initialization semantics: multiple source sessions
with globals and top-level executable statements reject explicitly. Dependency
ordering, cycles, aggregate/global GC acceptance, ordinary command integration,
and all five strategy application comparisons remain outstanding.

### Checked source graph initialization order

The graph entry now computes dependency postorder using an explicit DFS stack
and canonical source import edges. A source owner initializes once, after its
dependencies, with declarations retaining source order. Export wrappers unwrap
to checked variable declarations. Imported global aliases with the same exact
declaration and checked type share the defining numeric slot; they do not
produce another initializer.

Ordering authorization is internal: the public session lowering entry cannot
assert an unverified order. Discovered owners unreachable from entry source
imports, module dependency edges without corresponding source imports, and
cycles reject explicitly. Reexport initialization edges and cyclic initialization
semantics remain unsupported rather than inferred from incidental discovery
order. Arbitrary top-level statements remain unsupported.

A real three-layer fixture initializes a constant seed, a dependent exported
constant, and entry mutable state. Three executions after destroying all source
owners and moving the program pass. Public unordered-session lowering rejects.
The guarded Debug frontend passed. Ordinary command integration and equivalent
five-strategy application measurements remain outstanding.

### Owned callable metadata for runtime integration

The direct source program now owns copied function names, canonical callable
signature identities, and completion type identities. Their order matches the
function table: canonical named functions, lambdas, then initializer functions.
Initializer void signatures enter the checked type graph before their temporary
source representations expire. No source Type or Symbol pointers survive.

The module/global acceptance validates metadata after source teardown and owner
movement. Existing 33 closure and callback executions publish complete callable
signature and completion tables to the typed runtime, matching its product
registration contract. Guarded Debug frontend acceptance passed; scoped review
found no issue.

Product integration still requires replacing runtime service binders that depend
on IRModule with checked program contracts. HTTP, database, JSON and filesystem
service coverage, ordinary command integration and equivalent five-strategy
measurements remain outstanding. These metadata checks are correctness evidence,
not startup or throughput evidence.

### Record service binding from owned type nodes

Host record schema and runtime layout validation now has one implementation
accepting a numeric checked graph node. It verifies concrete nominal provenance,
nonvariant status, field uniqueness, child bounds and types, and layout ownership.
The caller must select the nominal node through its authenticated host contract;
matching fields alone does not establish a host type. Legacy IR anchor selection
uses the same validator rather than maintaining separate schema logic. Its
selection dependency remains until checked source host contracts are published.

The source record fixture binds after source teardown and movement, validates
reordered field indices, and rejects absent fields, wrong kinds and invalid node
indices. Guarded frontend acceptance passed. Standalone CMake compilation found
that the type graph header used enum AST definitions through incidental include
order; the header now includes its own AST dependency. HTTP request-value and
rate-limit-value acceptance rebuilt and passed 2/2. Ordinary direct-source
service integration and equivalent five-strategy measurements remain pending.

### Source-owned authenticated host nominal nodes

Complete source-session discovery consults the compiler's existing resolver for
ready standard-library nominal declarations. Only already captured types publish
numeric host-contract nodes. Unused host types add no graph nodes; conflicting
checked definitions reject. Candidate publication is private, so public manual
function lowering cannot assert an authenticated host nominal identity.

The RateLimitDecision fixture imports the actual standard-library declaration.
After source teardown and owner movement, its numeric contract node binds the
existing rate-limit service through the common checked record schema validator.
A maximum-one bucket allows its first request and rejects its second. The guarded
Debug frontend passed. Compound host invocation production, other service
binders, interface/source split acceptance and ordinary command integration
remain outstanding. This is correctness evidence, not performance evidence.

### Direct compound host result execution

Direct host calls now validate nominal parameters and results against exact
checked types authenticated by source-session host contracts. Primitive and
void cases retain explicit scalar checks. Borrowed nominal type maps exist only
during lowering; executable calls retain numeric host ABI identities.

A synthetic source fixture uses the std.http builtin capability context and
imports the actual std.httpTypes declaration. It calls the existing limiter twice,
stores compound results, and reads fields through the existing record runtime.
After source teardown and owner movement, execution returns true for first-allow
and second-deny behavior. Every callback forces GC using only constant roots
and backend-published roots, including local copies and field reads. Manual
lowering without the authenticated nominal map rejects. Guarded Debug frontend
acceptance passed. This is not a full std.http or ordinary product result.

Compound indirect host calls, constructed task/nullable/array host contracts,
remaining service binding, ordinary integration and equivalent five-strategy
application measurements remain outstanding. No performance result is claimed.

### Indirect compound host calls

First-class host values validate complete checked parameter and result types,
using the same rule as direct host calls. An indirect call's compound completion
ABI identity comes from exact equality with an authenticated captured nominal
contract. Ambiguous identities reject; unrelated program callback results retain
no host identity and continue to use program signature validation.

The limiter fixture now executes a direct call followed by a host function value
forwarded through a typed function parameter and invoked indirectly. The compound
result returns to the caller, is copied to local storage, and fields are read
under forced GC at every service/helper boundary after source teardown. It returns
true for first-allow and second-deny behavior. The local callback form also passed
before parameter forwarding was added. Final guarded Debug frontend passed;
scoped C++ review found no issue. Ordinary command integration and equivalent
five-strategy application acceptance remain incomplete; no performance result.

### HTTP listener configuration from checked program metadata

HttpServerConfigValues now binds compiler-selected numeric type nodes. Its
legacy IR nominal selector delegates to the same shared record validator,
removing the separate field/layout validation loop. Both paths create the same
value-arena, layout, and field-index owner; address and numeric configuration
validation remain in the common reader.

A real std.httpTypes import and ServerConfig construction execute after source
owners are destroyed and the checked program moves. Existing record operations
force GC; the reader recovers address, port and body limit. Foreign-owner reads,
invalid node indices and a port above 65535 reject. Guarded Debug frontend
acceptance and rebuilt existing configuration acceptance passed (1/1). Scoped
C++ review found no blocker. This does not establish socket listening or ordinary
direct-source HTTP execution. Request/response/service registration integration
and equivalent five-strategy measurements remain outstanding.

### HTTP response binding from checked program nodes

Response and Header contract nodes now bind through the shared record schema
validator. The response's dynamic headers-array edge must match the authenticated
Header node, with the same defining module and valid layouts. Legacy IR nominal
selection delegates to this same schema implementation. Status, header and body
reading retains the existing response behavior.

A real std.httpTypes source fixture constructs a status-201 response with a
content-type header and body. After frontend teardown and program movement,
record and array helper calls force GC and the reader recovers all response
components. Foreign owners, incorrect Header nodes and invalid indices reject.
Review exposed a malformed IR-name access; the shared provenance helper now
rejects null or empty names before constructing string views. The fixture also
checks null-name/nonzero-length metadata. Final guarded Debug frontend and
rebuilt response acceptance passed (1/1); scoped review approved the correction.
Socket transport, ordinary direct-source application integration and equivalent
five-strategy performance acceptance remain incomplete.

### HTTP request binding and synchronous source processing

Request/Header/MultipartPart bindings now accept authenticated numeric checked
program nodes. Legacy IR nominal selection delegates to one schema validator,
rejecting conflicting checked definitions. Nullable string children and dynamic
array element identities have explicit bounds and type validation.

A real std.httpTypes Request-to-Response source function runs after destroying
frontend owners and moving the program. The common request builder creates a
POST request with a header and binary body; existing record/array helpers force
GC during parameter copies, field reads, response construction and return. The
common response reader verifies status 200, path-derived body and preserved
content-type header. Foreign owners and incorrect nested contract nodes reject.
Final guarded Debug frontend and rebuilt existing request acceptance passed
(1/1); scoped C++ review found no blocker. This is synchronous component
acceptance, not socket listening or ordinary application integration. Async
handlers, service registration and equivalent five-strategy measurement remain
outstanding.

### Checked asynchronous function completion

Direct function lowering now accepts asynchronous declarations with checked
Task<T> callable results. The execution descriptor is asynchronous; body return
validation and completion metadata unwrap exactly one Task layer to T. Callable
signature metadata continues to identify Task<T>. Task-valued scalar parameters
and results use the existing task handle domain.

A source async function with immediate integer completion runs through the
existing C++ scheduler over three inputs after all frontend owners are destroyed
and the checked program moves. Complete callable and completion metadata are
installed before scheduler creation. Final guarded Debug frontend passed; scoped
review found no blocker. This proves immediate completion only: await suspension
and resumption, async child calls, task-parameter lifetimes, async HTTP service
registration and ordinary application integration remain outstanding. No
performance result is claimed.

### Direct await suspension and resumption

Await checks an asynchronous function, an exact checked Task completion type,
and its canonical owned type identity. Operand lowering may itself change the
active block; suspension terminates its actual exit, resumes in a new block, and
emits RESUME_VALUE. Void resume uses the existing absent-result convention.
Existing CFG compilation owns continuation liveness and suspension spills.

Eight source scenarios over three inputs produce 24 independent executions,
including the earlier immediate-completion scenario. Added cases exercise child
await, task parameter forwarding, void await, conditional phi merges, scalar and
array locals retained across suspension, and async array argument/result
transport. Each execution owns a fresh program and scheduler, avoiding reuse of
the ValueStore's scheduler callable-validator lifetime. Frontend owners are
destroyed before execution. Full callable/completion identities and scheduler
value roots are installed; heap helpers force collection using constants and
backend-published roots. Final guarded Debug frontend passed; scoped review
found no issue. External host tasks, cancellation, failure propagation, async
HTTP registration, ordinary command integration and equivalent five-strategy
application performance acceptance remain outstanding.

### JSON service binding without generic IR

The JSON encoder now accepts compiler-authenticated numeric JsonValue and
JsonField nodes through `JsonValueHost::bind_checked`. Both the existing IR
producer and the direct checked-source producer use one recursive schema
validation implementation. The service retains graph indices and layouts,
not frontend pointers. Payload and record-child indices are checked before
dereferencing, and the standard dynamic Array/Object contract is enforced.

The frontend acceptance case captures the actual standard-library recursive
JSON types directly from checked source, binds layouts, and verifies successful
binding plus absent-node and swapped-node rejection. The guarded C++ frontend
suite passed after review repairs on 2026-10-02. This case establishes schema
binding only; it does not establish JSON expression lowering, encoder output,
HTTP integration, source-owner teardown behavior, or performance improvement.

The ordinary command still generates generic IR in `src/main.cpp` before
`vj_cpp_product_run`. The runtime runner still obtains retained host signatures
from `CheckedScalarProgramSet`, and filesystem/database setup still selects
nominal declarations through IR metadata. These dependencies must move to the
owned checked-program contract before generic IR can be removed from product
startup. No new five-strategy performance result is claimed by this change.

### Owned direct-source host signatures

`CheckedSourceProgram` discovers compiler-identified host declarations used
by checked identifiers, members, and calls during its existing source type
discovery traversal. It captures complete function signatures in the same
owned type graph as executable functions. Repeated declarations for one host
identity must have equal checked signatures. Runtime lookup validates the
registry module identity and returns a graph node, never a frontend pointer.
The expression lowerer still validates the compiler contract before publishing
an executable program; signature discovery alone does not authenticate an
executable host call.

The existing direct/indirect limiter acceptance case now checks the owned
function node, return edge, wrong-module rejection, and absent-host rejection
after analyzer/type/arena teardown and program move. The guarded C++ frontend
suite passed. Review found no blocking issue. No Rust code changed.

This is a prerequisite for shared runtime service setup. The ordinary runner
still uses the IR producer and has not been switched to the source owner.
Constructed host contracts such as Task<Response> remain unsupported by the
direct expression contract matcher; retaining their signatures does not make
their calls executable. End-to-end performance remains unverified.

### Constructed host contracts

Direct checked-source host matching now traverses the existing compiler-owned
contract DAG for arrays, nullable qualifiers, task completion types, and full
callback signatures. Nominal/enum leaves continue to require authenticated
checked-type equality. Dynamic array extent, callback arity, generic and
variadic restrictions, and nullability are validated. This does not add a
second host contract registry.

Indirect host result identity selection uses that same matcher for every
registered type, including constructed task types. Ambiguous matches fail.
Program function calls retain independent owned callable signature checks.

Two ClockSleep capability-context source cases, one direct and one through a
function value, now lower await of Task<void>. After source-owner teardown
and program move, tests verify signature edges and both emitted task scalar
and VoidTask ABI result identity, then compile the checked CFG. The guarded
C++ frontend suite passed after review. The capability-context fixtures do
not execute external timers or establish pending-task settlement, cancellation,
HTTP listener behavior, or performance. Runtime representations not supported
by expression lowering remain rejected even when their contracts match.

A cache-space cleanup exposed stale Zig manifest references to a reclaimed
archive. Rebuildable manifest state was invalidated and the same guarded
frontend target rebuilt successfully; no product semantics or disk watermark
was changed. Ordinary source integration and five-strategy acceptance remain
incomplete.

### Checked-source external task execution

The direct and indirect ClockSleep capability-context cases now execute through
the existing C++ scheduler with a controlled external host callback. Four fresh
program/scheduler owners cover successful settlement and rejection. Each
source allocates an array before awaiting the external Task and reads it after
resumption. Tests install owned callable and completion metadata, observe
PENDING, reject a wrong scalar completion, then settle void or propagate host
rejection. The callback is invoked once.

Collection while parked uses `collect_scheduler_values` with no additional
host roots. A preliminary test incorrectly used bare ValueStore collection,
which omits scheduler-owned parked frame roots; that test failed after sweeping
the saved array. The corrected test uses the runtime's existing coordinated
collector and passes. No runtime workaround or root retention patch was added.
Frontend/type/arena owners are destroyed before execution, and scheduler
destruction precedes compiled program and value-owner destruction.

The guarded frontend suite passed on 2026-10-02. These cases establish external
task protocol execution, heap survival, and failure propagation for the checked
source path. They do not establish real timer eventing, socket I/O, cancellation,
HTTP service registration, ordinary command integration, or performance.

### Direct checked-source HTTP request dispatch

A checked-source async Request-to-Response handler now executes through the
existing `HttpRequestDispatch`, including an awaited async child. The frontend
owner is destroyed before runtime binding and execution. Numeric standard
nominal nodes bind the existing request and response codecs; callable and
completion identities are installed from the owned program.

The test explicitly creates a controlled external service-lifetime Task.
Without an active external service, a fulfilled entry task correctly prevents
further host dispatch; this runtime lifecycle rule was retained. The test
submits two requests, rejects a duplicate identity, aborts one, publishes
dispatch-retained roots, and invokes coordinated collection before execution.
The surviving response validates status 200, body /checked, and the unchanged
content-type header; the aborted request is drained without sending. Tracking
is empty afterward, and the service task is settled before scheduler teardown.

The guarded frontend suite passed. This establishes dispatcher interoperability,
async child completion, and abort ownership for the direct source producer. It
does not establish a real HttpService listener, socket transport, request-body
business processing, ordinary command integration, or performance.

### Filesystem binding without generic IR

`FilesystemHost::create_checked` accepts an optional authenticated metadata
node. Its existing IR entry selects the nominal anchor as before; both producers
use the same schema binding and directory/lifetime setup. The timestamp field
requires a nullable integer with a valid child edge. No independent filesystem
implementation or runtime selector was introduced. The service borrows its
ValueStore, which must outlive it.

The acceptance case captures the actual std.fsTypes source graph, destroys
frontend owners, moves the program, and binds the filesystem service without
an IRModule. It reads the existing fsTypes source file through the native
filesystem implementation, checks file kind and exact filesystem-reported
size, and retains the metadata record through explicit GC. Invalid node and
empty entry inputs are rejected. The guarded frontend suite and scoped review
passed. This establishes service binding and real synchronous metadata I/O,
not source-level FsMetadata call lowering or asynchronous filesystem behavior.
The ordinary runner still invokes the IR-producing entry, so no startup or
throughput improvement is claimed.

### Immutable Bytes and optional primitive transport

The direct source producer now maps Bytes to the existing heap-handle ABI and
nullable int/bool/string/Bytes to the existing nullable-handle ABI. Bytes and
optional scalar boxes are immutable, so local/parameter/return transport does
not invoke record or array copy helpers. Record/array copying is unchanged;
nullable aggregate transport remains rejected until its value semantics are
implemented. No alternative runtime representation was introduced.

Execution tests preserve binary Bytes content containing NUL and 255, all bits
of a boxed optional integer, and canonical Null through parameters, locals,
and returns. GC occurs before and after execution. The filesystem case now
executes checked source that reads FileMetadata.modifiedUnixSeconds and
returns int?, validating the exact immutable optional value. Frontend owners
are destroyed before execution. The guarded frontend suite passed. These
results establish transport and field access, not nullable construction,
narrowing, arithmetic, general unions, product integration, or performance.

### Short-circuit optional coalescing

Direct source lowering now handles `??` for the supported nullable primitive
representations. It checks complete inner/result/fallback type agreement,
evaluates the optional once, and uses the existing OptionalRuntime HasValue
and Unwrap operations. The fallback is emitted only in the absent branch.
A phi merges actual branch exit blocks, including async resumption blocks.
No eager fallback evaluation or special prepared execution path is used.

Four fresh program owners cover sync/async fallback with present/null optional
integers. A mutable global counts fallback side effects: present yields 42
without mutation; absence yields 7 plus one counted mutation. Optional helper
callbacks collect the published roots, and frontend owners are destroyed
before execution. The guarded frontend suite passed. Other primitive kinds,
externally pending fallbacks, nullable construction, product integration, and
performance are not established by these cases.

### Real application graph diagnostic and async import repair

The frontend acceptance executable has a diagnostic-only
`--checked-source-graph <entry>` mode. It parses and completely checks the entry
graph, attempts direct lowering, and exits without executing user code. It is
not a product selector or a benchmark path. Use the repository's actual case,
`vjblog/api.vj`; an uppercase spelling on a case-insensitive filesystem does
not satisfy the resolver's exact-case contract.

The real VJBlog graph initially failed because namespace alias clock::sleep
had `(int) -> void` while the canonical async declaration had
`(int) -> Task<void>`. Imported signature reconstruction used the source body
return annotation without converting it to the async callable return type.
The reconstruction owner now wraps that annotation once for the C++ product,
matching declaration checking. Finalized signature paths return earlier and
are not wrapped again. A real std.clock namespace import regression checks
the Task<void> result and complete equality with the canonical declaration.
The guarded frontend suite passed, and the real graph passed this former
blocking check.

The next observed failure is unsupported TYPE_ANY (source kind 13) during
type graph capture. Direct discovery currently includes all functions from
checked module scopes. Before selecting a dynamic-value implementation,
separate complete static checking from executable reachability and determine
which such declarations are actually required by the application. This is
a remaining design/integration issue, not an established performance root
cause. The ordinary product still generates generic IR. No end-to-end
execution or new five-strategy benchmark result is claimed.

### Executable declaration closure after complete checking

The graph entry now selects executable declarations after validating every
checked session in the transitive import graph. Roots are the selected entry
and every global initializer; checked call targets and first-class callable
identifiers/members add declarations to a worklist. Nested lambda bodies are
visited. Every alias of each selected declaration is retained, preserving one
canonical executable identity. Missing referenced definition owners reject.
Module initializer discovery and dependency order are unchanged. Explicit
session/function-set component APIs continue to lower the supplied set using
the same lowering implementation. No new product selector was introduced.

The regression fully checks an unused any-valued function while emitting only
main, its first-class callback target, a global initializer helper, and the
initializer. After frontend teardown, execution returns 12 for input 7, proving
that callback discovery and initialization were retained. The guarded frontend
suite passed.

The real VJBlog probe now passes the former unsupported TYPE_ANY capture point
and reaches `serveHttp`, whose parameter 1 is TYPE_ALIAS (19) in both checked
binding and signature. The direct value classifier has not normalized this
checked Handler alias. This is the next observed integration blocker. Selection
does not prove full application lowering or execution, and no startup or
throughput result is claimed. A null guard was added to diagnostic type-kind
rendering after the last suite; it does not change selection semantics.

## Transparent aliases in direct execution classification

The real `vjblog/api.vj` graph passed complete static checking but rejected the `Handler` parameter of `serveHttp` because the source type was a transparent alias. Direct lowering now follows resolved alias and inference-binding edges before classifying runtime values. It preserves nullable qualifiers along those edges, uses the original source identity for aggregate layout lookup, and rejects unresolved or cyclic transparent chains without expanding aggregate children.

The guarded C++ frontend suite passes, including scalar alias parameters and results executed after frontend teardown. The real application diagnostic advances to an unsupported binary operator in `scanTag`. This is partial application coverage, not successful product integration or startup performance evidence. Ordinary `vj run` still uses generic IR; direct-source startup and throughput remain unmeasured.

## Comparisons and string operators in direct checked CFG

Integer `>`, `<=`, `>=`, and `!=` normalize to existing less-than/equality and Boolean inversion instructions. Both operands are evaluated in source order before reversing SSA operands, so side effects and suspension order do not change. String `+`, `==`, and `!=` use existing compiler host contracts, including their registered module and result identities. No execution strategy or runtime opcode was added.

The guarded frontend suite passes. Twenty-four integer executions cover six comparisons, signed inputs, equality boundaries, and side-effect order. Three string executions cover empty, ASCII, and UTF-8 inputs with forced collection, distinct equal allocations, and both comparison outcomes. Scoped read-only review found no blocking issue. A separately identified optional-alias coalesce identity error was fixed and tested with present and null values.

The real application diagnostic now advances past `scanTag` comparisons and `print` concatenation to the nominal `JsonValue` enum completion of `parseJsonValue`. The existing type graph and variant runtime already represent this enum; direct value transport classification and its correct copy contract are the next boundary to implement. This diagnostic executes no user effects. Ordinary product cutover and equivalent performance measurements remain incomplete.

## Nominal enum value transport

Direct checked CFG now classifies non-nullable nominal enums as handles when their checked layout is owned by the program. Local copying uses the existing variant copy operation, which validates the layout and shares immutable variant handles. Mutable aggregate payloads retain the existing value snapshot semantics on construction and extraction. Nullable enums remain unsupported.

The guarded frontend suite passes four real `std.jsonValue` transport cases after frontend teardown: unit, integer, string, and recursive array payloads. Forced collection uses published runtime roots; collection with only the returned value retains its payload. Mutating the original array after construction or an extracted array after return does not change the enum snapshot.

The real application diagnostic advances past `parseJsonValue` to `integer`, whose body matches `SqlValue::Integer(number)` and a wildcard using returning blocks. The next missing direct CFG form is checked pattern matching. This is application coverage evidence only; ordinary product startup still uses generic IR and performance remains unmeasured.

## Checked enum pattern matching

The checker now publishes borrowed pattern type, payload binding identity, and resolved variant identity. AST clones clear these facts. Rechecking clears the whole pattern subtree before republishing, including a failed no-symbol check. Direct lowering uses these checked owners rather than looking up names after checking scopes have exited.

Enum match lowering evaluates the subject once and selects existing variant runtime tests and payload extraction. Arm locals are scoped by identity, terminal blocks retain their return terminators, and value-producing fallthrough arms feed phi inputs from their actual exit blocks. Supported patterns are enum alternatives with an identifier or wildcard payload, plus a final wildcard; exhaustive matches may omit the wildcard when every unique variant ordinal from the same enum is present. The final exhaustive alternative needs no further test. More complex patterns remain explicit rejections.

The guarded frontend suite passes 21 real JsonValue executions: all seven alternatives across returning blocks, value arms feeding outer arithmetic, and exhaustive value arms. Frontend teardown precedes execution and each helper forces collection with published roots. Async match execution, nested destructuring, guarded patterns, and alternative patterns remain unverified or unsupported. Read-only review found no remaining blocking issue after metadata invalidation was corrected.

The real application graph advances past `integer` to the Float payload binding in `sqlText`. Its exact diagnostic is source type kind 4, whose direct producer classification is missing although the execution ABI already defines Float slots. Ordinary product integration and five-strategy performance acceptance remain incomplete.

## Float value transport

The direct source producer now maps non-nullable source Float, including transparent aliases, to the existing Float CFG slot type. No runtime representation, opcode, or execution strategy was added. The guarded frontend suite passes six parameter/local/return executions after frontend teardown, preserving exact bits for positive and negative zero, a subnormal, 1.5, infinity, and a NaN payload. Scoped read-only review found no blocking issue. Nullable Float, Float arithmetic, and Float literals are outside this acceptance.

The real application graph advances past Float pattern payload classification in `sqlText` to enum construction. The source uses `JsonValue::Float(number)`; its scope-access callee has no retained checked symbol field, so the producer cannot construct from a canonical checked variant identity yet. This boundary must be fixed in checking and cloning before lowering enum constructors, rather than resolving names again in the backend. Ordinary product cutover and five-strategy performance acceptance remain incomplete.

## Checked enum construction

Scope checking publishes the resolved enum-member Symbol identity. Scope expression construction initializes it, cloning clears it, and checking invalidates it before early exits. The field has no default member initializer so the enclosing AST expression union remains trivially constructible.

Direct lowering validates the enum owner, owned runtime layout, ordinal discriminant, and supported payload shape. Unit scope accesses and single tuple-payload calls use the existing variant constructor. Calls retain their checked callable signature and exact argument/result type checks. Struct-payload, multi-payload, generic, and chained namespace constructors remain explicit unsupported or unverified forms.

The guarded frontend suite passes six real JsonValue executions: conditional unit/integer construction, Float payload bits including signed zero, and empty/nonempty String payloads. Frontend teardown precedes execution; helpers force collection using published roots and result-only collection preserves the output payload. No new runtime representation or strategy path was introduced.

The real application graph advances past `sqlText` to `parseQuery` in `std.url`. The missing statement is an array for-in loop; its body also uses array append. These are the next direct producer boundaries. Ordinary product cutover and equivalent five-strategy startup/runtime measurements remain incomplete.

## Checked array iteration and array members

Array for-in lowering uses checked pattern type and binding identities. It evaluates and copies the iterable once, retains its length, and uses a local index with separate header, body, increment latch, and exit. Continue targets the latch; break targets the exit. Item reads use existing value-copy semantics, and loop-local identities are removed after the body. Pattern rechecking invalidates the entire subtree before republishing binding facts.

Member checking publishes explicit ArrayLength and ArrayAppend operations after ordinary receiver type and mutation validation. Factories initialize and clones clear this metadata. Direct lowering consumes the checked operation rather than dispatching on source names, validates the receiver layout and argument signature, and invokes the existing array runtime. Append currently requires an identifier receiver. Member/index receivers return value copies and need a general checked lvalue writeback owner; emitting append on those copies would silently lose mutation. Two valid checked nested append fixtures therefore assert explicit lowering rejection until that owner exists. This remains required work, not a permanent language restriction.

The guarded frontend suite passes ten execution cases covering snapshot mutation isolation, continue/break, nested loops, empty arrays, early return, aggregate items, wildcard bindings, await in a loop body, append/length, and appending to the source during iteration. Helper callbacks force collection using published roots. Escaped iteration closures, range iteration, and destructuring patterns are outside this acceptance.

The real application graph advances through std.url parseQuery to queryRows, whose coalesce uses an optional aggregate rather than a primitive. Ordinary product integration and equivalent five-strategy performance acceptance remain incomplete.

## Nullable arrays and qualifier-preserving inference

Nullable array source types map to the owned inner array layout and existing nullable handle ABI. Present values use the ordinary checked array handle; absence is canonical Null. Coalesce uses the existing optional array contract, evaluates its fallback only when absent, and merges actual branch exits, including async fallback exits. Copy boundaries branch on presence: present arrays are unwrapped, copied, and wrapped; Null bypasses copying. This preserves array value semantics rather than sharing mutable storage.

A regression exposed a semantic root cause: local variable inference eagerly called type_resolve on the initializer, erasing nullable qualifiers carried by transparent aliases. The variable storage contract became nonnullable while the expression retained a nullable ABI. Inference now preserves the checked inferred type. Shape consumers may resolve aliases without changing the storage contract. Owned graph discovery also captures declaration, pattern, and referenced binding types instead of relying exclusively on expression types.

The final guarded frontend suite passes. Four new matrix coalesce executions cover present/absent values and sync/async fallbacks with exact side-effect counts. Two copy executions cover nullable alias parameters, unannotated local inference, assignment, return, independent input/output mutation, and canonical absence. A scoped caller root retains the input during helper collection for alias-isolation assertions; separate result-only collection verifies output lifetime. Scoped review found no remaining blocking issue.

The real application graph advances past queryRows to an unsupported binary operator in validYear. Nullable records/variants, general nullable construction/narrowing, nested lvalue writeback, ordinary product integration, and equivalent five-strategy performance acceptance remain incomplete.

## String ordering

Direct checked source lowering now derives string relational operators from the existing StringCompare compiler host contract. It evaluates both source operands in order, compares the normalized signed ordering with zero, and uses existing integer less-than and Boolean inversion instructions. No runtime representation or opcode was added.

The guarded frontend suite passes three string executions over empty, ASCII, and UTF-8 inputs. The fixture covers strict ordering, equality boundaries, and false comparisons, with eleven forced collection callbacks per execution. Scoped review found no blocking issue. The real application graph advances through validYear to an unsupported binary operator in safeInteger. Ordinary product integration and five-strategy performance acceptance remain incomplete.

## Integer division and remaining product cutover (2026-10-02)

The direct checked-source producer now lowers integer division and remainder to
the existing integer runtime (module 20, Int result ABI). Both source operands
are evaluated left to right. No generic IR or new runtime arithmetic mechanism
is introduced. The frontend suite passed with fourteen execution cases covering
signed operands, zero numerators, division by zero, and the signed minimum
overflow boundary after the frontend owner was destroyed. Read-only C++ review
found no blocking issue; a dedicated operand side-effect regression remains absent.

The real VJBlog checked-source diagnostic progressed past `safeInteger` and now
rejects the nullable path-segment comparison with `null` in `routeParameters`.
This is a compiler coverage result, not application execution or performance
evidence.

Ordinary product startup still builds generic IR in `src/main.cpp` and passes it
to `CheckedScalarProgramSet::lower` in `cpp_product_runner.cpp`. Removing this
repeated representation construction requires completing direct-source coverage,
moving remaining host binding ownership to checked types, and replacing that
product boundary. Keeping the diagnostic producer alongside the ordinary path
is temporary migration work, not the target architecture. Only ordinary-path
equivalent benchmarks after cutover can establish the startup benefit.

The design reference is [V8's lazy parsing explanation](https://v8.dev/blog/preparser):
retain resolved information to avoid repeated analysis and separate validation
from executable code generation. VJ retains complete static checking before user
effects; V8's preparsing policy is not substituted for that language contract.

## Checked null presence comparisons (2026-10-02)

The direct producer supports equality and inequality between a checked optional
and a null literal, in either operand order, including grouped literals. It uses
the existing optional runtime's `HasValue` operation and negates presence for
equality. Present zero, false, and empty reference values remain present.
Null/null literal comparisons emit checked boolean constants. Coalesce and
presence comparison share one optional inner-identity resolver. General
optional-value equality is not implemented by this change.

The semantic checker previously rejected `Bytes? == null` because it required
the inner Bytes value to be equatable. Presence checks now accept a nullable
operand independently of inner-value equality, before struct operator lookup.
This does not add Bytes content equality.

The guarded frontend suite passed 80 optional executions across int, bool,
string, Bytes, and array values, direct and nested aliases, both operand orders,
and absent/present values. Forty additional executions cover null/null
constants. Frontend storage is destroyed before execution; optional runtime
callbacks force collection. Read-only C++ review found no remaining blocker.
A suspected intermediate-alias qualifier issue did not reproduce in the exact
source regression; no broader type-nullability rewrite was made.

The real VJBlog diagnostic progressed to `applyApiPolicies`, where `response` is
declared without an initializer and assigned in conditional branches. Supporting
that shape requires initialization analysis rather than synthesizing a default
value. A read must be preceded by assignment on every reachable path; paths
terminated by return must not participate in the continuation intersection, and
a loop body alone must not prove assignment after a possibly zero-trip loop.
Captures and suspension must preserve the same initialization invariant.
The direct product path remains incomplete, and performance is unmeasured.

## Direct VJBlog source graph passes lowering (2026-10-02)

The guarded C++ frontend suite passed after two owning-design repairs.

Local declarations can now reserve checked storage without an initializer; no
default value is synthesized. Before publishing the function tables, a forward
must analysis intersects initialization facts from reachable predecessors, with
parameters and closure environment slots initialized at entry. Stores generate
facts; loads and closure captures require facts at their instruction position.
Packed bitsets and a successor worklist converge over loop and suspension edges.
Twelve executions cover complete and nested branch assignment, terminating
predecessors, Response records with collection, and assignment before loops.
Five negative cases reject missing, partial, loop-only, self-read, and
capture-before-assignment initialization. Read-only C++ review found no blocking
issue. This producer check does not yet validate uncalled bodies removed from
the executable closure; full frontend integration remains required.

Reference: [Rust MIR dataflow analysis](https://rustc-dev-guide.rust-lang.org/mir/dataflow.html).
The borrowed mechanism is control-flow propagation and fixed-point convergence,
not Rust's ownership or move semantics.

The next real-application failure revealed a lambda publication defect: an
unused annotated array parameter had a checked ARRAY(INT) binding but an UNKNOWN
callable parameter. `type_check_lambda` had returned an earlier contextual
signature rather than the checked parameter types. It now rebuilds the callable
signature with the checked parameters while preserving the contextual return
contract. Named and lambda parameter types are also explicit roots of the
owned checked graph. Three execution regressions cover an unused array parameter
after frontend teardown and with helper collection.

`vj-cpp-frontend-test --checked-source-graph vjblog/api.vj` now exits zero and
reports `checked functions=455`. This diagnostic parses and semantically checks
the real graph, then emits checked-source execution tables without generic IR.
It does not execute HTTP, database, or user effects and is not an ordinary-path
benchmark. Product runner and host binding cutover, full initialization checking,
and the five-strategy equivalent benchmark remain open acceptance work.

## Database services consume owned type metadata (2026-10-02)

`SqlValueCodec` now accepts only a compiler-selected checked graph node, owned
layouts, and the live ValueStore. The retired `IRType` binding entry point was
deleted, and existing component tests use numeric IDs from their graph capture.
The binder validates nominal enum metadata, exact alternatives and payload
kinds, unique tags, dynamic parameter/result array layouts, and owner identity.
It retains numeric layout IDs and tags only. The compiler must authenticate the
selected nominal contract; shape matching alone is not authentication.

The ordinary product runner selects Database from the retained authenticated
DbOpen Task result and SqlValue from the retained DbQuery parameter-array child.
Database record fields and query completion layout are checked against owned
metadata. These database service bindings no longer read IR nominal anchors.
Other product services and the compilation boundary still require migration.

The frontend suite and both SQL codec/database task component tests passed.
The direct-source VJBlog diagnostic now also validates the actual standard
Database and SqlValue nominal bindings and the query result layout, reporting
455 checked functions and two database schemas. A source-defined SQL enum
roundtrip covers all five payloads, signed minimum integers, negative zero,
embedded NUL strings, empty rows, frontend teardown, forced collection, and
invalid node/owner rejection. Read-only C++ review found no blocking issue.

After deletion of the retired binder, the ordinary cpp-typed-slot-interpreter
Debug product was rebuilt. The normal `vj run` VJBlog route smoke passed
`/health`, `/api/posts`, and `/api/metadata`: HTTP 200, JSON bodies, expected
public fields, and the nosniff header. It used a consistent SQLite backup in an
isolated temporary VJBLOG_ROOT. The smoke terminates its child with SIGINT and
does not establish graceful shutdown, equivalent Node workload acceptance,
startup performance, or throughput. Evidence is stored in
`docs/plan/evidence/cpp-owned-db-binding-route-smoke-2026-10-02.json`.

### Current-stage strategy acceptance

| Build flag | Current-stage correctness evidence | Current-stage performance |
| --- | --- | --- |
| cpp-native-baseline | Not rerun for this change | Unknown |
| cpp-typed-slot-interpreter | Debug frontend, SQL/database components, ordinary route smoke passed | Unknown |
| cpp-tiered-jit | Not rerun for this change | Unknown |
| cpp-trace-jit | Not rerun for this change | Unknown |
| cpp-whole-program-aot | Not rerun for this change | Unknown |

Earlier five-strategy measurements remain historical results for their recorded
source versions. They are not measurements of this direct-source producer.
Full source-body initialization checking, remaining service ownership, the
ordinary product compilation cutover, and equivalent five-strategy benchmarks
remain required.
