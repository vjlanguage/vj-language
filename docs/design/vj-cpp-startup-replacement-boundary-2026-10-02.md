# C++ Startup Replacement Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: proposed implementation boundary, supported by current source inspection and diagnostic evidence. The direct producer is not implemented. No startup improvement is claimed.

## Observed ownership problem

The ordinary C++ path produces generic IR before `CheckedScalarProgramSet` translates that IR into the execution contract. `ASTCallExpr` retains syntax, but does not itself publish the selected declaration, checked argument conversions, or an instantiated signature. The IR builder contains additional declaration resolution, imported-function admission, function-reference construction, and argument preparation. This is evidence of split responsibilities; the diagnostic does not establish the total avoidable cost.

The nanosecond diagnostic on the fixed 19-path read workload measured 441 body translations at 8.164628 ms inclusive, 1,243 function-reference constructions at 1.762710 ms, 1,275 argument translations at 1.245537 ms, 3,002 definition-owner queries at 0.245773 ms, and 858 imported-function admissions at 0.313135 ms. Categories overlap and must not be summed. Instrumentation changes execution cost. The 30-request run qualifies responses but is not a performance comparison.

Evidence: `../plan/evidence/cpp-ir-nanosecond-attribution-2026-10-02-summary.json` and the adjacent raw TSV, response result, and log. Previous per-record microsecond zeros were below-resolution observations, not proof of zero cumulative cost.

## Mature implementation mechanisms

[V8 lazy parsing](https://v8.dev/blog/preparser) separates discovering functions from generating executable bodies. Its JavaScript validation contract differs from VJ, so deferring VJ static checking is not an acceptable transfer. The transferable mechanism is separating validation from executable materialization.

[Go compiler structure](https://go.dev/src/cmd/compile/README) separates syntax/type checking from subsequent compiler representations. [Go Unified IR](https://go.dev/src/cmd/compile/internal/noder/README) serializes checked information for downstream consumers. The transferable mechanism is an authoritative checked program whose decisions survive lowering. Go also has multiple representations; deleting a representation alone does not guarantee a benefit.

## Replacement contract

One compilation session owns the module graph, syntax, canonical types, checked definitions, and diagnostics. Complete checking of all transitive static imports, including uncalled bodies, finishes before any application effect.

The checker publishes call facts indexed by stable expression identity: selected definition and module identity, direct or indirect dispatch, instantiated parameter/result types, argument conversions, receiver binding, and effects. Closure capture and suspension facts have explicit owners. Backend lowering must not reconstruct semantic decisions from spelling or filesystem paths.

The executable producer consumes these facts and emits the existing backend-neutral checked CFG directly. All five C++ backends consume the same contract. Generic IR is removed from the ordinary C++ execution path once coverage and equivalence gates pass; it is not retained as a permanent fallback.

Executable bodies may be materialized on first use only after checking has succeeded. The descriptor retains the checked program owner. Publication is single-owner and follows declared, materializing, ready, or failed states. Recursive calls refer to stable function identities; they do not recursively materialize callees. Allocation or internal lowering failure is reported explicitly. First-use cost remains part of first-response and sustained measurements.

## Implementation order and acceptance

1. Inventory every semantic fact currently reconstructed by generic IR and CFG lowering, including overloads, generics, interfaces, host bindings, closures, async frames, globals, and exceptions. Assign one owner to each fact.
2. Publish checked call facts in C++ with session-owned lifetimes and validate against current behavior. Do not change Rust.
3. Build a direct CFG producer and use ordinary language fixtures to verify calls, captures, effects, aggregate layouts, and suspension behavior. Unsupported forms must fail explicitly during development.
4. Run the complete fixed application through ordinary `vj run`, including error and lifecycle contracts. Remove the replaced production owner after these gates pass.
5. Compare uninstrumented binaries with repeated alternating Node controls. Record cold source startup, first valid response across paths, sustained throughput, p95, CPU per valid response, and memory. Measure warm artifact startup separately.

Potential benefit: eliminate generic-IR construction and conversion work, then move executable materialization outside startup where appropriate. This is an unmeasured hypothesis, not an estimated speedup. Semantic checking may remain a substantial independent cost and requires its own architecture-level attribution.

## Initial signature publication

The C++ checker now publishes `ASTCallExpr::checked_signature` and the implicit receiver parameter count after ordinary non-generic argument validation succeeds without new errors. These are borrowed semantic-arena references. Rechecking clears prior facts before validation. Generic and early-return call forms remain unpublished. This does not identify an overload declaration, capture dispatch, conversions, or host identity, and no backend consumes it yet. Consumers must not interpret absence as permission to recover semantics from a name.

The guarded Debug `test-lambda-semantic` target passed 33/33 tests, including signature publication and invalidation after replacing a valid argument with an incompatible argument. This establishes only the initial signature contract. The direct producer and measured improvement remain incomplete.

Source inspection also identified `ir_builder_select_function_overload` as a semantic decision currently owned by IR, including matching source type spelling against literal kinds. Before downstream consumers use published signatures, overload selection must have one semantic owner and explicit ambiguity, default-argument, import-identity, and generic rules. Moving this decision is a correctness requirement, not merely a lookup optimization.

## Overload ownership reproduction and rejected implementation

Two C++ semantic fixtures reproduce a declaration-order defect: `choose(int)` followed by `choose(string)` rejects `choose("text")` with an expected-int diagnostic and an int return type; reversing declarations accepts the same call. The guarded Debug lambda semantic run produced 34/35 passing tests before any selector change. Reproduction sources are retained under `../plan/evidence/cpp-overload-owner-reproduction-2026-10-02/`.

A proposed canonical-type scorer made both scalar cases pass (35/35), but review rejected it: eager argument checking during candidate probing can leak contextual-lambda diagnostics and inferred AST state; generic candidates require inference and substitution before compatibility checks. The attempted scorer and its IR consumers were removed. The order defect remains unresolved. No speedup is claimed, and the scalar green result is not acceptance of the rejected implementation.

The next semantic owner must separate candidate inference from committed checking. Candidate results own substitutions, expected argument types, conversions, applicability, and ranking without publishing rejected-candidate diagnostics or expression facts. Complete ambiguity detection retains all equally ranked best candidates. Once selection succeeds, checking commits the winner's context and publishes a stable definition identity and instantiated signature. This contract must cover contextual callbacks, explicit type arguments, constraints, defaults, variadic arguments, imported identities, and repeated checking before IR name-based selection can be removed.

## Candidate inference primitive implemented

`vj::semantic::probe_call_candidate` now accepts known argument types or contextual callback arity, rather than source expressions. Generic bindings are local; explicit type arguments, inferred bindings, default bindings, constraints, and substitution are considered before compatibility scoring. Unknown context has a separate result from an inapplicable signature. Scratch storage and resulting types use the checked program arena; allocation failure does not rely on C++ exceptions.

The primitive performs no expression-body checking and publishes no AST facts or diagnostics. `Applicable` means signature and shape viability only: the eventual selected call must still undergo committed expression checking. Unconstrained zero-parameter variadic signatures preserve the existing builtin contract. It is not connected to ordinary call selection yet; the declaration-order defect is still present there. Dependent generic defaults/constraints, nested generic callbacks, and contextual expression forms require additional contract coverage before integration.

The guarded Debug `test-lambda-semantic` command passed 35/35 tests after review fixes. New cases check generic inference and substituted parameter/result types, explicit-type conflict without diagnostics, preservation of the original generic signature, callback arity comparison without a body, and unconstrained variadic acceptance. No benchmark was run for this unintegrated component, and no performance gain is claimed.

## Candidate selection implemented

`select_call_candidate` now selects among already probed results without allocation, expression checking, or diagnostic publication. It preserves equal best-cost ambiguity, propagates allocation failure, and retains an unresolved candidate as `NeedsContext` even if a known applicable candidate exists. A strictly better cost clears earlier ties; three equal candidates cannot accidentally restore a unique winner. Empty and wholly inapplicable sets return `NoMatch`.

This division follows the distinction between probing and confirmation described in the [Rust compiler method lookup guide](https://rustc-dev-guide.rust-lang.org/hir-typeck/method-lookup.html). [Swift's type checker documentation](https://github.com/swiftlang/swift/blob/main/docs/TypeChecker.md) likewise separates solving and ranking from application of conversions and overload choices. VJ's provisional conversion cost is not Swift's complete solution ranking or a proven language-wide overload policy. Specificity, contextual inference, and committed checking remain required before ordinary-path integration.

The Debug lambda semantic target passed 36/36 tests. Selection tests cover three-way ties, a better candidate after a tie, unresolved-context and allocation failures, empty sets, and no-match results. The dedicated rerun records stdout in `../plan/evidence/cpp-call-candidate-selection-debug-2026-10-02.log`. No performance result is inferred from these component tests.

## Ordinary identifier-call integration

The C++ call checker now probes overload signatures, retains local generic bindings and contextual callback/array constraints, selects a candidate, and validates arguments with the selected instantiated signature. Callback annotations participate in viability without body checks; committed lambda checking installs the winning concrete context while preserving explicit annotations. Arrays retain recursive element constraints and a derived ordinary type where independent element types are known. Shape matching respects fixed lengths, spread element types, and `any` targets.

After successful validation, `checked_target` publishes the declaration symbol and `checked_signature` publishes the validated signature. The two overloaded identifier call paths in IR consume this identity when available. Legacy IR selection still exists for unconverted paths and must be removed only after remaining semantic coverage; this is not a completed direct CFG producer or complete contextual solver.

The Debug lambda semantic run passed 43/43 tests. New integrated cases cover both declaration orders, generic versus concrete overloads, callbacks selected by another argument, instantiated generic callback context, contextual arrays, explicit callback parameter annotations, and contextual arrays accepted by `any`. The full output is `../plan/evidence/cpp-overload-integration-debug-2026-10-02.log`. Core Debug tests passed before the final callback/array delta; their earlier log must not be treated as final-revision core acceptance. The ReleaseFast product build and ordinary application qualification are separate gates. No startup or throughput improvement is claimed from the semantic tests.

### Product-path qualification after contextual fixes

The ReleaseFast typed-slot product build completed successfully. An uninstrumented ordinary cold-source VJBlog run then qualified all 19 fixed public-read paths and all 30 load responses (status, body, and relevant headers), with `failure: null` and `equivalenceValidated: true`. Evidence: `../plan/evidence/cpp-overload-integration-product-2026-10-02.json` and adjacent log. This is a correctness smoke run, not a repeated Node comparison or performance result. Its short CPU sample has insufficient resolution and must not support a zero-cost claim. Process termination remains SIGTERM, so this does not prove graceful application shutdown.

The final integrated semantic suite passed 43/43 tests. Review fixes added explicit callback annotation constraints, concrete context installation before lambda-body checking, recursively represented arrays, fixed-length matching, dynamic-length spread element matching, and normal compatibility for array values accepted by `any`. Full contextual overload solving for remaining expression forms and deletion of legacy IR selection remain incomplete.

## IR overload selector retired and declaration ABI ownership corrected

The legacy IR overload scorer was deleted (8,870 bytes). Its two identifier-call consumers now require the semantic target and report missing checked facts rather than selecting from literal kinds or source spelling. Grouped callees and namespace/member selection are not covered by this deletion.

Ordinary execution uncovered a second ownership defect: reversing declarations passed semantic checking but one executable call failed its checked parameter ABI. Function lowering preferred a same-named parameter symbol from another body over the function declaration's signature. In the C++ product path, complete declaration signatures now exclusively supply their parameter ABI: converted parameters bypass subsequent textual/body-name recovery. Receiver offsets remain separate. Conversion failure frees the temporary parameter array and restores the symbol scope. Paths lacking complete declaration signatures are still unconverted; this is not the complete direct producer.

Evidence before the ABI fix is `../plan/evidence/cpp-semantic-overload-owner-product-fixtures-before-abi-fix-2026-10-02.json`. Final ordinary-run value checks are `../plan/evidence/cpp-semantic-overload-owner-product-fixtures-2026-10-02.json`: both declaration orders verify the expected string result through an executed conditional. A wrong-value negative control reaches division by zero and exits unsuccessfully, establishing that the value oracle runs. An initial attempt to observe values with bare `println` hit an unbound host reference; this is a remaining host-catalog coverage issue, not proof of overload failure.

Five core Debug targets passed after exclusive signature consumption, before the final conversion-failure cleanup delta; that cleanup was reviewed and the final ReleaseFast product build succeeded. The final ordinary VJBlog cold-source qualification passed all 19 public-read paths and all 30 response status/body/header checks. Result: `../plan/evidence/cpp-semantic-overload-owner-product-2026-10-02.json`. These qualification runs do not establish a performance gain, all-five-backend parity, full application semantics, or graceful shutdown. Current Node-relative performance remains unmeasured for this revision.

### Final core regression and five-strategy build checkpoint

The final revision passed the five guarded Debug targets: IR builder, lambda semantics, lambda type system, modules, and semantic analyzer. Evidence: `../plan/evidence/cpp-semantic-overload-owner-final-core-debug-2026-10-02.log`. A five-strategy ReleaseFast build is in progress under `zig-out/performance/cpp-semantic-overload-owner-five-2026-10-02/`. The stage records source file hashes, per-flag build commands/logs, and retained binary hashes. This checkpoint is not five-backend acceptance or a performance conclusion. Qualification and repeated paired Node measurements remain pending.

## Current-revision attribution refresh

The completed five-strategy qualification and uninstrumented comparison are recorded in [the final result](vj-cpp-semantic-ownership-five-result-2026-10-02.md), superseding the earlier in-progress checkpoint.

Three additional ordinary source runs with startup tracing and without the detailed IR profiler qualified the fixed 19 read paths. Semantic analysis measured 20.135–20.341 ms, including source-interface preparation at 19.595–19.804 ms. These are nested scopes: interface preparation includes dependency work and must not be added to semantic analysis or described as type checking alone. Generic IR generation measured 12.584–13.199 ms; checked-program lowering measured 6.093–6.277 ms. Typed program setup measured 4.790–4.838 ms.

Separate runs with the detailed function profiler measured IR generation at 19.660–20.133 ms. Profiling includes timing, record collection, and synchronous output. The difference is an observer-effect warning, not a randomized causal estimate or product improvement. Old 44/75 ms figures do not describe this revision. Raw runs and the compact phase summary are under `../plan/evidence/cpp-semantic-owner-current-startup-*2026-10-02*`.

The next architectural targets are the dependency preparation owner and the generic-IR-to-checked-CFG pipeline. Dependency preparation needs disjoint attribution for graph resolution, source parsing, declarations, and body checking before selecting its replacement. The direct CFG producer must consume authoritative checked facts, preserve complete static checking, and replace the old production owner after ordinary-path qualification. No benefit is claimed until uninstrumented equivalent comparisons pass.

### Dependency preparation decomposition

Three current-revision diagnostic runs qualified the ordinary 19-path application. The existing source-interface profiler reported 51 modules and 168 edges per run. Graph preparation took 11.981–12.096 ms, containing module load scopes at 5.423–5.513 ms and edge scans at 5.711–5.860 ms. Promotion took 8.354–8.409 ms inside publication at 8.441–8.497 ms. Total preparation was 20.436–20.537 ms. These include diagnostic logging and are not uninstrumented benchmark results. Evidence: `../plan/evidence/cpp-current-dependency-preparation-summary-2026-10-02.json` and adjacent raw result/log.

Current ownership findings: the parsed AST survives promotion, so this path does not reparse each module during promotion. However, it constructs a shallow exported-symbol/type interface and subsequently clears derived interface state before full semantic analysis. The startup graph also canonicalizes each import target and then calls `build_paths_equal`, which performs two additional `realpath` calls for self-import detection. The latter is repeated identity work in graph admission, not evidence that filesystem resolution explains the full startup gap. Per-edge records in the benchmark diagnostic output are truncated; aggregate summaries survive, but retained records cannot support a complete per-module ranking.

Replacement invariants: normalize source identity once per compilation session; bind graph edges to stable module identities; preserve direct-self-import rejection and dependency-cycle rejection; parse each source once; separate declaration publication from full body validation without publishing unchecked executable behavior. Deleting shallow publication requires auditing all parse-only consumers rather than changing their readiness contract silently.

## Checked identifier identity publication

The C++ AST now retains `ASTIdentifier::checked_binding`, borrowed from the semantic session. Identifier checking clears stale identity before lookup, publishes the accepted binding before flow narrowing, and leaves failed lookup/private-builtin rejection unset. Selected overloaded identifier calls replace this binding with the selected target. Cloning copies syntax only and does not copy the borrowed symbol. Symbol scopes retain symbols until their table is destroyed; consumers must remain within the checked session lifetime. Complete graph checking remains the gate before executable consumption.

The IR interface-type preference now consumes the checked identity when present. Unchecked tooling paths retain lookup; this is an intermediate migration and not a completed direct CFG producer. Type capture, host registry binding, captures, async suspension, globals, and canonical CFG identity are still owned partly by generic IR and must be replaced explicitly.

Guarded Debug acceptance: lambda semantics 44/44 (including checked binding publication and invalidation after rechecking against an empty table) and IR builder 44/44. Scoped C++ review found no concrete lifetime or initialization blocker. An initial header build error was corrected by declaring the pointer as `struct Symbol*`, avoiding an include-order dependency. The current revision has not been rebuilt/qualified through ordinary ReleaseFast application execution or compared across five strategies. Previous five-strategy results apply to the preceding syntax-only revision; no performance improvement is claimed for identifier publication.

### Identifier publication: ordinary application gate

The ReleaseFast typed-slot product build completed. Three uninstrumented ordinary cold-source VJBlog runs qualified all 19 fixed public-read paths and 30 validated responses per run. Evidence: `../plan/evidence/cpp-checked-identifier-binding-product-2026-10-02.json` and adjacent log. This establishes scoped product correctness for the current binding publication; it is not a throughput comparison or complete application acceptance.

The next identity boundary is declaration-to-slot mapping. `ir_builder_translate_function` still obtains parameter symbols by name before assigning their allocas; lambda parameter mapping does likewise. Identifier translation also checks name-indexed local values and capture names before semantic lookup. A checked binding cannot replace these consumers safely until parameter/local/capture declarations publish the same identities used by checked references. Direct CFG construction must map these identities to per-function slots, preserve lexical shadowing, and reject cross-function values. Generic IR remains the current product handoff.

## Checked parameter-to-slot identity

`ASTParam` now retains the checking session's parameter symbol. Function and lambda checking clear all parameter bindings at entry, including rechecks without a symbol table and early error paths; successful parameter definition publishes the current symbol. Parameter cloning explicitly clears borrowed bindings. Function and lambda lowering use the published identity for parameter-to-alloca mapping, with lookup retained only for unchecked/cloned inputs. This is an intermediate consumer migration; name-indexed local lookup and capture handling still exist, so the generic-IR owner has not been removed.

The new semantic test verifies that a lambda parameter and its body reference carry the same symbol, cloning clears the parameter binding, and symbol-free rechecking invalidates the prior binding. Guarded Debug suites passed: lambda semantics 45/45 and IR builder 44/44. Scoped review identified the initial conditional-clearing issue; entry-level clearing fixed it and final review approved. A later assertion concern was retracted after source verification confirmed the existing symbol-free identifier guard. ReleaseFast typed-slot build passed. Product qualification evidence is recorded separately under `../plan/evidence/cpp-checked-parameter-binding-product-2026-10-02.*`; no performance improvement or five-backend acceptance is inferred from this component verification.

## Checked local declaration-to-slot identity

Ordinary variable declarations now clear and publish `ASTVarDecl::checked_binding` in the type checker. Clones discard this borrowed identity. Local declaration lowering uses the checked symbol to register its slot. Identifier reads preserve explicit capture transport first, then consult this identity-to-value mapping before spelling-based local lookup, rejecting values from another function. Unchecked forms, assignment, pattern bindings, and capture selection still need migration; generic IR remains the product owner.

Guarded Debug verification passed lambda semantics 45/45 and IR builder 44/44; scoped C++ review found no blocker. ReleaseFast typed-slot build passed. The ordinary `shadowedLocals.vj` fixture verifies nested same-named variables and same-named parameters/locals across two functions. Its wrong-result negative control reaches division by zero, establishing that the value oracle executes. Evidence: `../plan/evidence/cpp-checked-local-binding-2026-10-02/`. Three ordinary cold-source VJBlog runs qualified all 19 fixed public-read paths and 90 total load responses; evidence: `../plan/evidence/cpp-checked-local-binding-product-2026-10-02.json` and adjacent log. These are correctness gates, not evidence of a performance gain or five-strategy acceptance for this revision. Rust was not modified.

## Checked assignment target identity

Simple identifier assignment lowering now uses the target's checked binding for symbol resolution and slot selection before name-indexed local fallback. Existing compound operations, explicit capture transport, and cross-function local-value filtering remain. Capture selection itself is still name-based and precedes local identity selection; closure shadowing is not fully migrated.

Guarded Debug tests passed lambda semantics 45/45 and IR builder 44/44. The ReleaseFast typed-slot build completed. Ordinary source execution of `shadowedWrites.vj` verifies outer and nested same-named mutable variables with +=, *=, and -=; the wrong-result negative control reaches division by zero. Evidence: `../plan/evidence/cpp-checked-assignment-binding-2026-10-02/results.json` and adjacent source fixtures. Scoped C++ review approved the delta. This component result does not establish full application acceptance, five-backend parity, a performance improvement, or deletion of generic IR.

## Capture precedence and postfix scalar ownership

Ordinary execution exposed a real closure-shadowing failure: a lambda with a same-named local selected an outer capture by spelling before considering the checked local slot. The current-function checked slot now wins for reads, assignment, and increment/decrement; values owned by an outer function still require capture transport. This fixes consumer precedence but does not replace name-based capture collection or nested capture forwarding.

The postfix extension exposed a separate ownership mismatch: scalar old-value snapshots were emitted as `IR_COPY`, which the checked backend interprets as a record operation requiring layout metadata. Postfix lowering now returns the original loaded SSA value after emitting the new store; no copy is needed because that SSA value is immutable.

The initial failing closure run and the intermediate postfix rejection are preserved in `../plan/evidence/cpp-capture-identity-reproduction-2026-10-02/results.json` and `after.json`. Final ReleaseFast ordinary runs in `final.json` pass local closure shadowing, external mutable capture, shadowed postfix increment, explicit postfix old/new value checks, and a wrong-value negative control that reaches division by zero. Final guarded Debug tests passed semantics 45/45 and IR builder 44/44. These correctness fixtures are not performance benchmarks. Ordinary full-application and five-strategy qualification for this revision remain separate gates, and generic IR remains in the product path.
