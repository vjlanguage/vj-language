# Runtime Backend Validation Reset

Date: 2026-11-23  
Status: Active validation plan; architecture selection is provisional.  
Owner: Runtime implementation maintainers.

## Purpose

Replace the former P1–P7 optimization sequence as the active implementation
roadmap. The former status and quantitative acceptance documents are archived
under [`archive/optimization-p1-p7/`](archive/optimization-p1-p7/). Their
summary measurements and recorded score snapshots remain historical facts; the
high-volume raw P1–P7 experiment trees were purged at the user's request (see
the [cleanup receipt](archive/optimization-p1-p7/evidence-purge-2026-11-23.json)).
This plan does not rewrite or inherit the old acceptance totals.

The new goal is to select and validate one maintainable execution path for the
current checked-program work, using real backend-service and automation
workloads. Do not add execution tiers or performance claims until correctness,
ownership, and workload evidence justify them.

## Current evidence and scope

- The repository's Rust `engine` is a separate implementation scope; this plan
  does not make it the ordinary product owner or select a permanent host
  language.
- The Rust package already contains a specialized interpreter and an optional
  Cranelift native-baseline prototype. `engine/src/native_baseline.rs` explicitly
  describes the prototype as incomplete and fail-closed for unsupported CFG.
- The first check is therefore a bounded feasibility test of the existing
  prototype, not an adoption decision, full-language qualification, or
  performance experiment.
- Target for the first check: native ARM64 macOS,
  `aarch64-apple-darwin`, Rust `1.98.1`, debug test profile. Interpreter and
  native-baseline builds use separate stable target directories.
- The optional native backend is pinned to Cranelift `0.135.2` by
  `engine/Cargo.toml`/`engine/Cargo.lock`.

## Design principles

1. **One semantic boundary.** Fully check the transitive static-import graph
   before effects, then lower the admitted entry to the checked typed CFG.
   Execution backends consume that representation rather than reimplementing
   source semantics.
2. **Keep a reference executor.** The specialized interpreter is the
   correctness oracle. Compare observable values, errors, host effects, task
   outcomes, and resource cleanup against native execution for equivalent
   inputs.
3. **Prefer one native backend before tiering.** Evaluate Cranelift against the
   current CFG and runtime contracts. Do not add trace JIT, speculative
   specialization, or additional selectors until representative profiles prove
   a concrete need and a single native path is semantically complete enough.
4. **Fail closed at the owning boundary.** Unsupported forms must be rejected
   before user-visible effects or use an explicitly specified checked fallback.
   Never silently substitute another backend.
5. **Measure total cost.** If correctness and coverage qualify a backend, include
   compile time, cold startup, steady-state service metrics, peak memory, and
   cleanup. Compare the same producer, target, fixture, request set, and
   externally visible behavior.
6. **Keep evidence atomic and reproducible.** One module per process with fresh
   mutable state and module-owned output/evidence. Performance measurements run
   only on native ARM64 and only after a frozen plan names the primary metric,
   comparison, and decision rule.

## Validation stages

### V0 — Same checked program, interpreter versus Cranelift

**Status: passed for the bounded scalar slice; broader coverage remains open.**

- Use the existing fully checked integer program `func main() -> int { return
  6 * 7; }`.
- Run the same isolated test once with
  `solution-specialized-interpreter` and once with
  `solution-native-baseline`.
- Require both runs to return integer `42`, pass the ordinary checked-program
  pipeline, and exit successfully. Keep each Cargo target directory and test
  process separate.
- Also run the native code-generation smoke that verifies the checked integer
  CFG is compiled to callable machine code.
- This stage establishes only a small supported-slice equivalence. It does not
  establish broad language parity, product suitability, or a speedup.
- ARM64 macOS result: interpreter and native baseline each passed the same test
  with one selected test and expected result `42`; the focused native
  code-generation test also passed. All three processes exited zero. Details
  and producer identities are in the [V0 acquisition evidence](evidence/runtime-backend-validation/cranelift-interpreter-smoke-arm64-20261123-r1/).

### V1 — Coverage and failure-boundary matrix

- **Status: in progress; scalar, function-value, recursion/cleanup, Boolean
  and String Host ABI, async task-outcome, async-cancellation, String safepoint
  root-lifecycle, scalar CLI automation, synchronous `[Int]` construction/index,
  nominal Int/String struct and struct-array differentials, and direct named,
  noncapturing sync-closure, async named-function struct-field dispatch, and
  String-valued and nominal HTTP Response task continuations, full
  Request/[PathParameter] -> Task<Response> field dispatch, and statically
  analyzed indexed async dispatch from finite Route arrays, including append,
  public `httpRouter.serve` middleware composition and one HTTP callback,
  captured-closure storage and invocation from nominal Route values (including a
  Database-shaped capture), and actual VJBlog taxonomy route construction,
  passed.**
  Differential cells compare the same checked CFG under the Cranelift baseline
  and a fresh reference interpreter state. This remains a small subset, not the
  full matrix. Per-cell status below is chronological; later cells supersede
  earlier capability snapshots when they cover the same execution path.
- Enumerate representative checked-CFG features from the current backend
  workloads: scalar control flow, direct and indirect calls, aggregates and
  strings, host operations, async suspension/resumption, cancellation,
  allocation/GC roots, errors, and shutdown.
- For every feature, require interpreter/native outcome equivalence, or a
  specific pre-effect rejection/fallback contract. Record unsupported cases
  rather than hiding them behind feature aliases.
- Prioritize one backend-service task and one automation task before coding
  toward broader runtime claims. The initial candidates and their current
  Cranelift boundaries are recorded below.
- Gate: all selected behavior, failure, cancellation, and cleanup cases pass
  independently. No performance claim.

#### Existing test inventory

| Behavior | Interpreter evidence | Cranelift evidence | V1 disposition |
|---|---|---|---|
| Whole-program checking, scalar arithmetic | `driver::tests::runs_entry_only_after_whole_program_check_and_cfg_lowering`; `driver::tests::executes_a_fully_checked_entry_through_the_product_pipeline` | The same selected product-pipeline tests under the native feature; `native_baseline::tests::compiles_checked_integer_cfg_to_native_machine_code` | Scalar same-input smoke and direct checked-CFG comparison pass. |
| Branches, direct calls, function values | `execution::tests::executes_checked_module_initialization_calls_branches_and_integer_rules`; `execution::tests::synchronous_calls_use_the_activation_stack_and_preserve_return_destinations` | `driver::tests::native_baseline_resolves_a_function_value_through_a_local_slot`; native dynamic-call lowering | New isolated source-CFG comparison passes for a local function value, a same-target merge, and a two-target mutable local. |
| Recursion and activation cleanup | `execution::tests::synchronous_calls_use_the_activation_stack_and_preserve_return_destinations` | `driver::tests::native_recursion_enforces_the_interpreter_activation_limit` | New same-CFG differential passes: both report `RecursionLimit`, then both sessions invoke a safe function and return `7`. |
| Async tasks, suspension and cancellation | `execution::tests::pending_await_resumes_the_async_task`; `execution::tests::nested_hot_async_calls_use_the_iterative_dispatcher` | `driver::tests::native_backend_creates_async_child_tasks_with_arguments`; `native_baseline::tests::native_generated_suspend_and_resume_preserve_task_result_type`; async outcome and cancellation differential tests | Same-CFG differentials pass success, host-error propagation, root cancellation during host wait, and same-session recovery. |
| Host ABI, Boolean and String values | `driver::tests::links_required_host_abi_before_running_a_checked_application`; common source tests under the interpreter feature | `driver::tests::native_backend_preserves_boolean_values_across_host_calls`; `driver::tests::native_backend_passes_string_literals_to_host_calls`; native safepoint tests | String and Boolean host calls now have direct same-CFG interpreter/Cranelift comparisons with independent host instances. |
| Aggregates, collections, closures, safepoints, shutdown | Interpreter tests include `execution::tests::constructs_nominal_structs_and_reads_fields_by_declaration_identity` and `execution::tests::array_for_in_preserves_order_break_continue_and_empty_exit`; cancellation/resource cases are in `execution.rs` | Same-CFG `[Int]/[String]`, nominal arrays, async function fields, Request/PathParameter Task<Response>, finite appended Route dispatch, actual `std.httpRouter.compileRoutes`/`dispatch`, a public `serve` callback through middleware composition, actual VJBlog taxonomy route construction, and the production async category handler with isolated mock database hosts. | Bounded arrays, value-mode captures, statically targeted closures, and the selected production category-handler path pass separate differentials. The handler test compares two mock database operations and JSON response construction; production SQLite, listener/socket and full service parity remain unproven. No GC/reclamation or unbounded-array support is claimed. |

The inventory distinguishes “a test exists” from “the same checked input has
been compared across backends.” Scalar, function-value, recursion/cleanup,
String/Boolean Host ABI, async task-outcome, async cancellation, a String local
live across a host-call safepoint, and the selected scalar CLI automation task
now have direct execution evidence. The String and `[Int]` safepoint cases check
root-path code generation and continued value usability, but do not force
garbage collection. The earlier array pre-effect rejection acquisition records
the pre-implementation boundary and is superseded by the scoped `[Int]` lowering
evidence below.

#### Selected representative workload candidates

| Role | Existing Rust-engine test | Checked-CFG features | Current Cranelift boundary |
|---|---|---|---|
| Backend service | `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json` | VJBlog taxonomy HTTP routes; async SQLite open/query; `Route` arrays and async named handlers; `JsonValue` arrays/objects; row indexing; String response construction | Same-CFG differentials now cover actual `compileRoutes`/`dispatch` and a separate production async category-handler call using isolated mock database hosts. Production SQLite, public `serveHttp` callback delivery for the VJBlog handler, listener/socket behavior, and end-to-end service parity remain unproven. |
| Automation | `engine/tests/cli.rs::native_baseline_runs_a_fully_checked_program_through_ordinary_cli` | CLI integer exit status; Int locals and mutation; conditional branch; direct recursive and ordinary function calls; Int arithmetic | Scoped Cranelift CLI test passed 1/1. Evidence: `docs/plan/evidence/runtime-backend-validation/cli-automation-native-arm64-20261123-r1/`. It does not qualify file/network automation or broader CLI semantics. |

The filesystem/bytes task `engine/tests/cli.rs::ordinary_run_uses_binary_byte_operations_and_filesystem_write` is retained as a later automation expansion candidate. Its Byte/aggregate operations and indexed access are outside the current Cranelift value tags and instruction lowerer.

### V1 eighth differential cell: String safepoint root lifecycle

- The same checked CFG keeps a String local live over an intervening host call,
  then passes it to a second host call. Independent interpreter and Cranelift
  hosts require the expected call order and exact String contents; each run
  returns `29`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/string-safepoint-lifecycle-arm64-20261123-r1/`.
- Scope limit: the test exercises the native safepoint root publication/lifetime
  path, but does not trigger collection. It is not evidence of GC correctness or
  aggregate support.

### V1 service candidate disposition

- `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json`
  remains the selected backend-service workload. Its checked path includes
  closures, route arrays, JSON aggregates, indexing, SQLite and HTTP host work.
- The bounded public-router callback path and the actual asynchronous category
  handler now pass separate same-CFG differentials. The handler differential
  uses deterministic mock database and response hosts; production SQLite,
  VJBlog callback delivery through `serveHttp`, and full service parity remain
  outside the covered slice. The Rust interpreter test remains reference
  workload evidence. Expand only from a concrete checked CFG boundary and
  retain pre-effect rejection for unsupported forms.

#### Historical captured-handler pre-effect rejection

- The first implementation rejected captured handler fields before execution.
  That result is retained as a historical baseline; it is superseded by the
  later captured-field storage and invocation differentials below.
- Validation at that revision: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/route-handler-pre-effect-rejection-arm64-20261123-r1/`.
- It does not define the current captured-closure boundary or qualify the
  selected VJBlog service.

#### Historical actual-router rejection evidence

- The historical isolated test loaded the actual `engine/stdlib/std/httpRouter.vj`
  graph, constructs its exported `Route` array with an async handler closure,
  and calls `httpRouter.serve`. The interpreter performs the marker filesystem
  effect, compiles both route indexes, and reaches a test-controlled stop at
  `serveHttp`. Its old assertion that the earliest rejection must be an indexed
  dynamic-call diagnostic is stale. Current lowering rejects the stored
  `Task<void>` local earlier, with `native baseline local stores require
  supported`, before entry execution; the marker path remains absent. The
  current regression is
  `driver::tests::native_backend_rejects_stored_server_task_before_filesystem_effect`.
- Validation: ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/real-http-router-callgraph-rejection-arm64-20261123-r1/`.
  The test provides a test-only `intrinsic.httpRouter` RouteIndex ABI and
  supplements missing standard-library imports in the current Rust host ABI
  table; `serveHttp` is deliberately stopped before opening a listener.
- Retain this as historical evidence only; do not use its old diagnostic as a
  current rule. Later isolated callback differentials below exercise actual
  Route dispatch and the public `serve` path for a bounded fixture.
- Storage note: the shared stable ARM64 target caches reached
  5,480,117,847 bytes, exceeding this acquisition's 5 GiB budget by
  111,408,727 bytes. Four lock-protected cleanups removed only obsolete Cargo
  incremental sessions; the current stable caches are 5,198,027,794 bytes and
  below the budget. Reconciliation receipts are retained in the acquisition
  directory above. Respect the remaining cache headroom before further builds.

### V1 thirteenth differential cell: direct named function field

- A checked `HandlerSlot { handler: addOne }` is stored in a local; Cranelift
  resolves `route.handler` to the unique direct function target and invokes it.
  Interpreter and Cranelift both return `42`.
- The supported slice is limited to direct named synchronous functions with no
  captures, Int/Bool parameters, and Int/Bool results. Function identity is
  stored in the owner-safe nominal value; closures and async handlers remain
  unsupported.
- Validation: native ARM64 function-field differential passed 1/1, and the
  real Route call-graph pre-effect rejection regression passed 1/1 in separate
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-direct-handler-native-differential-arm64-20261123-r1/`.
- Disposition: this is a bounded step toward handler dispatch, not general
  closure coverage or Route parity. The actual Route closure call remains
  explicitly rejected before host effects.

### V1 fourteenth differential cell: noncapturing closure field dispatch

- A checked `HandlerSlot` contains the closure `(value: int) => value + 1`.
  The closure has no captures, is represented by a synthetic callable code
  identity, compiled as a native function unit, recovered from the nominal
  field, and invoked. Interpreter and Cranelift both return `42`.
- This earlier cell established only the no-capture case. Later cells below
  establish bounded value-mode captures and static invocation from a nominal
  handler field.
- Validation at that revision: native ARM64 noncapturing closure differential
  passed 1/1; earlier captured-field rejection evidence remains historical.
  Evidence:
  `docs/plan/evidence/runtime-backend-validation/noncapturing-closure-handler-arm64-20261123-r1/`.
- Scope at this cell was limited to noncapturing synchronous closures with
  Int/Bool parameters/results and one statically known target. A sync closure
  may also return `Task<Int>` from a supported async child. Captured handler
  support is now bounded to value-mode, ABI-supported captures and a single
  checked target; async closure bodies, shared-cell captures, runtime-multiple
  targets, and the VJBlog `Task<Response>` handler path remain open. No service
  parity or performance claim is made.

### V1 fifteenth differential cell: closure-returned Task<Int>

- A nominal handler field stores a noncapturing synchronous closure with type
  `(int) -> Task<int>`. Its body calls an async named child; the async `main`
  awaits the returned task. The same checked CFG returns `42` in the
  interpreter and Cranelift.
- The native closure target analysis and async-dependency collection include
  closure code identities. Native locals now accept only the bounded
  `Task<Int/Bool>` result subset used by supported callable signatures; other
  task result types are not enabled by this change.
- Validation: the new ARM64 interpreter/Cranelift differential passed 1/1.
  The synchronous closure-field differential, captured-closure pre-effect
  rejection, and real `std.httpRouter` call-graph pre-effect rejection each
  passed 1/1 in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/noncapturing-closure-task-int-differential-arm64-20261123-r1/`.
- This is not yet the RouteHandler signature: the real handler is an async
  closure over `Request` and `[PathParameter]` returning `Task<Response>`, and
  dispatches through indexed route storage. The actual `std.httpRouter` serve
  call graph remains rejected before effects; no service parity is claimed.

### V1 sixteenth differential cell: async named function in a handler field

- A nominal `HandlerSlot` stores the async named function `later` through the
  type `(int) -> Task<int>`. The async caller invokes the field and awaits the
  returned task. Interpreter and Cranelift execute the same checked CFG and
  both return `42`.
- Native function-field target validation now distinguishes an async function
  body's `Int`/`Bool` result from its callable `Task<Int/Bool>` type. The
  statically known async target is compiled through the existing task-entry
  and continuation path; captures and unsupported parameter/result types
  remain outside this slice.
- Validation: ARM64 differential passed 1/1. The sync closure-field,
  capturing-closure pre-effect rejection, and actual `std.httpRouter`
  pre-effect rejection regressions each passed 1/1 in separate processes.
  Evidence:
  `docs/plan/evidence/runtime-backend-validation/async-named-handler-field-task-int-arm64-20261123-r1/`.
- This advances the callable/task ABI, not the full RouteHandler ABI: actual
  Request and `[PathParameter]` arguments, `Task<Response>`, indexed handler
  dispatch, and the `serveHttp` callback path remain unsupported.

### V1 seventeenth differential cell: String-valued task continuation

- An async named function stored in a handler field returns the pre-interned
  String literal `"task-string-result"`. Its async caller awaits the field
  call and passes the resumed String to a text host function. Independent
  interpreter and Cranelift runs both return the exact byte length, `18`.
- The native scheduler now interns String task outcomes in the session-owned
  native value arena before publishing them to a native continuation.
  `NativeResumeValue` validates both arena identity and the live generational
  handle before exposing the payload to generated code; active continuation
  roots retain the handle through resume.
- Validation: ARM64 String continuation differential passed 1/1. The async
  `Task<Int>` function-field differential, captured-closure pre-effect
  rejection, and actual `std.httpRouter` pre-effect rejection each passed 1/1
  in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-task-string-continuation-arm64-20261123-r1/`.
- Scope is deliberately narrow: the test's result is a pre-interned literal,
  and it does not establish bounded dynamic response-body allocation,
  composite `Response` encoding, or heap-handle spills across repeated awaits.
  RouteHandler parameters, indexed dispatch, and the actual serve callback
  path remain unimplemented.

### V1 eighteenth differential cell: stdlib Response task result

- The same checked CFG stores an async named function in a handler field with
  type `(int) -> Task<Response>`. The async child constructs the actual
  `std.httpTypes.Response` with a `Header` array, String body and file path,
  Int status, and Bool transfer flag. The caller awaits it, reads `body`, and
  passes the exact String to an independent text host. Interpreter and
  Cranelift both return `18`.
- Native struct values now accept Bool fields and bounded arrays of leaf
  nongeneric structs. Composite nominal results are carried through task
  settlement and continuation resume as session-owned heap handles; resume
  validates the arena and generational handle before exposing it. Struct
  construction validates the nested array and nominal identities.
- Validation: the ARM64 Response differential passed 1/1. String and Int task
  handler regressions, nominal struct-array regression, capturing-handler
  pre-effect rejection, and real `std.httpRouter` pre-effect rejection each
  passed 1/1 in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-http-response-task-handler-field-arm64-20261123-r1/`.
- Scope is one statically known handler with an Int argument and one await.
  It does not support Request/[PathParameter] parameters, dynamic/unbounded
  response strings, general composite handle spill across repeated awaits,
  indexed route-table dispatch, or the actual std.httpRouter serve callback.
  No HTTP/SQLite service parity is claimed.

### V1 nineteenth differential cell: stdlib PathParameter[] handler argument

- The test imports the actual `PathParameter` declaration from
  `std.httpRouter`, constructs a one-element array, stores an async named
  function in a handler field of type `([PathParameter]) -> Task<int>`, and
  invokes/awaits it. The child reads `parameters[0].value` and sends that exact
  String to `std.string.scalarLen`. Interpreter and Cranelift both return `2`.
- Native async task-call lowering now admits supported heap-handle arguments.
  The task adapter validates and normalizes the owner arena, decodes the
  nominal array, and stores a payload-only argument in the activation; root
  traversal reattaches and validates the arena before collection.
- Validation: ARM64 differential passed 1/1. The `Response` task differential,
  nominal struct-array regression, and actual `std.httpRouter` pre-effect
  rejection each passed 1/1 in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-path-parameter-handler-argument-arm64-20261123-r1/`.
- This is only the PathParameter-array half of RouteHandler inputs. `Request`,
  combined Request/[PathParameter] signatures, indexed route-table handler
  dispatch, and real `std.httpRouter.serve` execution remain unsupported.

### V1 twenty-first differential cell: combined Request/[PathParameter] Task<Response>

- The checked fixture uses the exact `std.httpTypes.Request`,
  `std.httpTypes.Response`, and `std.httpRouter.PathParameter` nominal types.
  An async named handler with type
  `(Request, [PathParameter]) -> Task<Response>` reads `request.path` and the
  path parameter, builds a Response whose status is the path length and whose
  body is the parameter value, then returns it through the native task
  continuation. The caller awaits the response and reads its status and body.
- Interpreter and Cranelift each observe `"/users/42"` followed by `"42"` at
  the text host and return `11`. The same test also retains a Task<Int> handler
  using the same Request and parameter values.
- Validation: ARM64 combined-signature differential passed 1/1; PathParameter
  heap-argument, single-argument Response task, captured-closure rejection,
  and real route call-graph pre-effect rejection regressions passed separately.
  Evidence:
  `docs/plan/evidence/runtime-backend-validation/combined-request-routehandler-response-arm64-20261123-r1/`.
- This is a statically known field target, not indexed route-table dispatch.
  The `std.httpRouter.serve` callback path and service workload remain
  unsupported; no service parity is claimed.

### V1 twentieth differential cell: stdlib Request and PathParameter[] arguments

- The fixture loads the actual `std.httpTypes.Request`, `Header`,
  `MultipartPart`, and `std.httpRouter.PathParameter` declarations. It
  constructs a Request with Header and MultipartPart arrays, Bytes fields,
  null optional String fields, and a Boolean field. A capture-free async
  named handler receives `(Request, [PathParameter])`, reads
  `request.path` and `parameters[0].value`, and returns their measured lengths.
  Independent interpreter and Cranelift runs both return `11` and observe the
  exact host strings `"/users/42"` and `"42"`.
- Native heap-value ABI now includes bounded Bytes handles; composite Request
  construction validates its Bytes, optional String, array element, and
  nominal identities. Native task-call arguments carry payload-only handles;
  the task adapter restores arena identity, and activation root traversal
  validates handles before tracing.
- Validation: ARM64 differential passed 1/1. The PathParameter-only,
  Response task, nominal struct-array, capturing-handler rejection, and real
  `std.httpRouter` pre-effect rejection regressions passed 1/1 each in isolated
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-request-handler-arguments-arm64-20261123-r1/`.
- This validates parameter transport and field reads, not the complete
  RouteHandler return signature. The tested handler returns `Task<Int>`; the
  combined `Task<Response>`, indexed dispatch, and actual serve callback remain
  unimplemented.

### V1 twenty-second differential cell: indexed async handlers in a Route array

- The fixture uses the actual stdlib `Route`, `Request`, `Response`, and
  `PathParameter` declarations. A bounded two-element `[Route]` literal holds
  two different async named handlers. The program selects `routes[1].handler`,
  passes Request and `[PathParameter]`, awaits `Task<Response>`, then reads the
  returned status/body. Interpreter and Cranelift both return `11`.
- Native function-target analysis carries possible struct values through
  nominal arrays, local array loads, dynamic indexing, and subsequent handler
  field reads. It derives the finite target union from the literal array.
  Multi-target async call lowering emits function-ID comparisons and creates
  the selected target's native task with the heap-handle arguments.
- Validation: ARM64 indexed Route-array differential passed 1/1. The combined
  Request/[PathParameter] Task<Response> field differential, captured-handler
  pre-effect rejection, and actual `std.httpRouter` route-graph pre-effect
  rejection each passed 1/1 in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-indexed-route-handler-dispatch-arm64-20261123-r1/`.
- This covers finite source Route-array literals, not the actual
  `std.httpRouter` compiled/mutated route table. Its `serveHttp` callback path
  is still unsupported and no service parity is claimed.
### V1 twenty-third differential cell: appended Route-array handler dispatch

- The indexed-handler differential now starts with `mut routes: [Route] = []`
  and appends two actual stdlib `Route` values with different async named
  handlers. It selects `routes[1].handler`, passes the actual Request and
  PathParameter array, awaits `Task<Response>`, and reads the result. Interpreter
  and Cranelift both return `11`; the selected handler's path and parameter
  values are observed in the same order.
- Native lowering adds an owner-safe, capacity-bounded `ArrayAppend` helper.
  Static target analysis adds appended struct values to the possible elements
  of a local array, carries them through local loads and dynamic indexing, and
  derives the finite handler target union used by multi-target async dispatch.
- Validation: appended Route-array differential passed 1/1. Combined Request /
  PathParameter Task<Response> field-call and actual std.httpRouter pre-effect
  rejection regressions each passed 1/1 in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-appended-route-array-dispatch-arm64-20261123-r1/`.
- This proves native append/index/dispatch for a source-local finite Route
  array. It does not yet cover `compileRoute`'s CompiledRoute values and their
  nested arrays, the stdlib route-index build, `serveHttp` callback delivery,
  or listener lifecycle. No service parity is claimed.
### V1 twenty-fourth differential cell: String-array route-compilation primitives

- A host `split` returns a bounded `[String]`; the program appends one segment to
  a new `[String]`, reads its length, indexes the appended value, and measures
  it. Interpreter and Cranelift both return `4` on the same checked CFG.
- Native host-result encoding now stores supported `[String]` results in the
  owner-scoped NativeValueStore. The bounded append helper mutates the existing
  owner handle, while length and index helpers validate the checked array type
  and handle generation. This covers the String-array primitives used by
  `compileRoute` for `segments` and `parameterNames`.
- Validation: ARM64 differential passed 1/1. The finite appended Route-array
  dispatch test and real `std.httpRouter` pre-effect rejection each passed 1/1
  in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-string-array-split-append-index-arm64-20261123-r1/`.
- This does not yet support arrays of `CompiledRoute` values, interprocedural
  handler propagation through the actual `compileRoutes` loop, or the serve
  callback path. No service parity is claimed.
### V1 twenty-fifth differential cell: CompiledRoute-shaped nested arrays

- A nongeneric `CompiledRoute`-shaped struct contains `[String]` segments,
  `[Int]` parameter indices, `[String]` parameter names, Bool metadata, and a
  direct function field. Native code stores it in a mutable local array with
  `ArrayAppend`, indexes it, recovers the handler, and invokes the handler.
  Interpreter and Cranelift both return `42`.
- Nominal-array eligibility now admits leaf structs whose fields include
  bounded primitive arrays. This keeps the array element itself shallow and
  avoids accepting recursively self-containing nominal arrays without a
  termination proof.
- Validation: ARM64 nested-array/handler differential passed 1/1. String-array
  split/append/index, indexed async Route-array dispatch, and actual
  std.httpRouter pre-effect rejection regressions each passed 1/1 in separate
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-compiled-route-shaped-array-arm64-20261123-r1/`.
- The fixture is structurally CompiledRoute-shaped but does not call private
  `std.httpRouter.compileRoute` or prove handler propagation through its
  Request/Route parameters and return. Actual interprocedural compileRoutes,
  serveHttp callback delivery, and service parity remain unimplemented.
### V1 twenty-sixth differential cell: handler summaries across a Route helper

- The fixture passes a Route containing one of two named handlers into a
  synchronous `compileRoute(Route) -> CompiledRoute`-shaped helper. The helper
  reads `route.handler` and returns a nominal value with nested primitive
  arrays and the handler field. Its caller appends that result to a mutable
  CompiledRoute-shaped array, indexes the array, and invokes the handler.
  Interpreter and Cranelift both return `42`.
- Native target analysis now propagates aggregate handler-field summaries from
  call arguments into struct parameters, through function return summaries,
  and back into call results. ArrayAppend and Index preserve the summary so
  multi-target dispatch remains statically bounded.
- Validation: ARM64 interprocedural handler-summary differential passed 1/1.
  CompiledRoute-shaped nested-array, finite indexed async Route-array, combined
  Request/PathParameter Task<Response>, and actual std.httpRouter pre-effect
  rejection regressions passed 1/1 each in isolated processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/native-compile-route-handler-summary-arm64-20261123-r1/`.
- This test uses a compileRoute-shaped fixture, not the private function in the
  actual std.httpRouter module. The actual `compileRoutes` loop, its full
  inter-module mutable table flow, and the serveHttp callback remain to be
  validated; no service parity is claimed.
### V1 ninth differential cell: synchronous Int-array construction and indexing

- The same checked CFG constructs `[41]`, stores it in a local, crosses an
  observable audit host call, then reads `items[0] + 1`. Both interpreter and
  Cranelift return `42` and perform exactly one host call. The array stays in
  the execution state's `NativeValueStore`; generated code carries only its
  opaque handle, and the live local is published in the native safepoint root
  map.
- Both backends then run `bad()`, whose negative index must report
  `RuntimeErrorKind::InvalidIndex`; each same session can subsequently run
  `safe()` and return `7`. No additional host call occurs.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/int-array-native-differential-arm64-20261123-r1/`.
- Scope: synchronous `[Int]` literals up to 4096 elements, local storage, and
  Int indexing only; an execution session is capped at 65,536 array handles
  and 262,144 total Int elements. Exceeding a cap returns
  `RuntimeErrorKind::HeapHandleExhausted`. No mutation, nested/non-Int arrays,
  aggregate return, host array arguments, collection, or reclamation is
  qualified. The owner/length/session-budget test passed separately in its own
  process. The earlier pre-effect rejection evidence remains historical:
  `docs/plan/evidence/runtime-backend-validation/service-array-rejection-arm64-20261123-r1/`.
- Disposition: this small backend addition benefits service/automation code
  that uses numeric collections and gives agents a narrow, checked failure and
  recovery contract. The boundary is explicit in typed CFG checks and two
  runtime helpers; the execution state owns generational handles, safepoint
  liveness marks live handles, and cumulative limits bound retention until
  session drop. Complexity is limited to literal/index lowering and owner
  helpers; collection, mutation, and general aggregate ABI remain excluded.
  Validation is the isolated ARM64 differential and owner-budget test above,
  not a performance result or acceptance of the full service workload.

### V1 tenth differential cell: owner-safe nominal Int structs

- The same checked CFG constructs `Pair { right: 20, left: 22 }`, keeps the
  value live across the audit host call, passes it to `total(pair)`, then reads
  fields by name. Interpreter and Cranelift both return `42` and perform one
  host call.
- `ExecutionState::NativeValueStore` owns the `RuntimeValue::Struct`; generated
  code carries only an owner-local generational handle. Safepoint liveness
  publishes the live local. Runtime helpers validate the checked TypeId and
  nominal DeclarationId, copy field names/Int values from call-scoped stack
  descriptors, and do not retain those pointers.
- Scope: nongeneric structs with up to 64 Int fields, with a cumulative limit
  of 65,536 struct handles and 262,144 total fields per session. Values live
  until session drop; no collection/reclamation is claimed. Generic, nested,
  non-Int fields, mutation, aggregate returns, and host struct arguments remain
  unsupported.
- Validation: ARM64 differential and separate NativeValueStore
  owner/identity/per-struct-limit tests passed 1/1 each. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-int-struct-native-differential-arm64-20261123-r1/`.
- This does not qualify the selected VJBlog service: Route fields include
  String and handler function values, while JSON/database/HTTP paths require
  additional aggregate and async capabilities.
- Disposition: this backend/service/automation slice gives agents a typed,
  owner-safe construction/access boundary with explicit validation and
  failures. Complexity is limited to two runtime helpers, call-scoped
  descriptors, and bounded session storage. It is not a performance result or
  a service-parity claim.

### V1 eleventh differential cell: nominal String fields

- The same checked CFG constructs `Label { code: 35, name: "payload" }`, calls
  the audit host while the struct remains live, passes it to `readName(label)`,
  reads the String field, then sends that String through the text Host ABI.
  Interpreter and Cranelift both observe host calls in order (`audit`, then
  `measure("payload")`) and return `42`.
- The native constructor validates the checked TypeId/DeclarationId and
  copies the String from an owner-validated handle into the session-owned
  struct. Construction and field-read helpers publish input handles to
  `ExecutionState` root scopes; generated code retains no Rust pointers.
- Scope remains nongeneric structs with at most 64 Int/String fields and the
  existing per-session struct/field budgets. Values are retained until session
  drop; the test does not force collection. Generic, nested, other field types,
  mutation, and aggregate returns remain unsupported.
- Validation: ARM64 String-field differential, Int-field regression, and
  owner/field-value test each passed 1/1 in separate processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-string-struct-native-differential-arm64-20261123-r1/`.
- Reassessment: String/Int fields advance value handling relevant to request
  and metadata structs, but the selected Route also contains a handler
  function, and its arrays, JSON values, closure dispatch, and async HTTP/SQLite
  work remain unsupported. No service parity is claimed.
- Disposition: this scoped addition benefits backend services and automation
  that pass typed metadata records, and gives agents an exact owner/type/field
  contract. Complexity is one generalized struct value descriptor plus two
  helpers and scoped roots. Validation is correctness-only, not performance or
  full-service acceptance.

### V1 twelfth differential cell: arrays of nominal Int/String structs

- The same checked CFG constructs `[Label]` with two nominal values, keeps the
  array live over an audit host call, reads `labels[1]`, extracts its String
  field, and passes that field to the text Host ABI. Interpreter and Cranelift
  both return `42`; both host sequences are `audit` then `measure("payload")`.
- The owner keeps the outer array in `NativeValueStore`; nominal element values
  use deduplicated generation-checked handles. The generated struct-array
  literal and index helpers root their inputs while resolving/copying values.
  Per-session array/struct quotas apply; no collection/reclamation is claimed.
- Validation: native ARM64 array differential and separate String-struct,
  Int-struct, and Int-array regression tests passed 1/1 each. Evidence:
  `docs/plan/evidence/runtime-backend-validation/nominal-struct-array-native-differential-arm64-20261123-r1/`.
- Route reassessment: Route arrays remain unsupported because Route's handler
  field is a function/closure rather than Int or String. JSON aggregates,
  closure-backed dispatch, and async HTTP/SQLite host paths are still outside
  this slice; no VJBlog service parity is claimed.
- Disposition: this supports service/automation metadata lists using the
  supported nominal type and gives agents explicit owner, index, and failure
  boundaries. Complexity is limited to one nominal-array literal/index ABI and
  owner-store helpers. Validation is correctness-only, not performance or
  full-service acceptance.

### V2 — Backend-owner decision

- Review V1 coverage, compile-time/complexity cost, target support, code
  ownership, artifact reproducibility, and the ability to diagnose or repair
  failures.
- Decide whether Cranelift is viable within the Rust engine scope, whether the
  existing ordinary product owner should remain selected, or whether a different
  backend experiment is warranted.
- Do not bridge Rust and the ordinary C++/Zig product or migrate product
  ownership without a separate explicit architecture decision.

### V3 — Performance qualification (only after V1/V2)

- Freeze a representative workload, exact producer/target/fixture, paired
  protocol, primary metric, guardrails, and acceptance rule before acquisition.
- Compare interpreter and native backend for the same observable contract.
  Report compile time, cold startup, p50/p95/p99, throughput, CPU per validated
  response, peak memory, and process/resource cleanup as applicable.
- If a single native backend cannot meet measured workload needs, use
  profile-backed evidence to justify at most one additional optimization tier.
- Do not rerun an unchanged candidate merely to move an interval.

## First acquisition: V0 ARM64 correctness smoke

- Target: `aarch64-apple-darwin`, macOS ARM64, Rust `1.98.1`.
- Test profile: Cargo debug unit-test profile; no benchmark or performance
  instrumentation.
- Interpreter target directory:
  `engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-debug-interpreter`
- Native-baseline target directory:
  `engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-debug-cranelift`
- Build-storage budget: 4 GiB total across the two stable target directories.
  Stop before exceeding this budget; retain matching target directories for
  reuse rather than creating per-run caches.
- Evidence budget: 16 MiB under
  `docs/plan/evidence/runtime-backend-validation/cranelift-interpreter-smoke-arm64-20261123-r1/`.
- Owner: runtime backend validation.
- Completion state: passed-scoped-correctness.
- Retirement plan: keep structured run results, exact test-output excerpts, and
  the manifest with the evidence; keep Cargo products only as stable matching
  build caches. Do not delete active or unarchived evidence.

### V1 first differential cell: same typed CFG

- Implementation: `engine/src/native_baseline.rs` now runs the exact checked
  CFG through `Interpreter` using a separate host/runtime owner and compares its
  result with direct Cranelift execution. The test fails if either the expected
  `42` or backend-to-reference parity changes.
- Validation: native ARM64, `solution-native-baseline`, one test in one process.
  This establishes the first V1 differential cell only; it does not establish
  broader coverage or performance.
- Evidence: `docs/plan/evidence/runtime-backend-validation/cranelift-interpreter-cfg-differential-arm64-20261123-r1/`.

### V1 second differential cell: function-value dispatch

- Implementation: the driver test compiles each source fixture once into a
  checked typed CFG, executes it with a fresh interpreter owner and then a
  fresh Cranelift execution owner, and compares the results.
- Cases: a function value stored in a local; a same-target control-flow merge;
  and a mutable local with two possible function targets.
- Validation: native ARM64 targeted test passed 1/1; all three source-derived
   cases returned `42` in both backends. Evidence:
  `docs/plan/evidence/runtime-backend-validation/function-value-differential-arm64-20261123-r1/`.
  No performance data.

### V1 third differential cell: recursion error and cleanup

- The same source-derived checked CFG is run in an interpreter session and a
  Cranelift session. Both must report `RecursionLimit`; each session then invokes
  `safe()` and must return `7`, proving caller state is reusable after failure.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/recursion-cleanup-differential-arm64-20261123-r2/`.
  The preceding compile-only failure is retained separately as r1.

### V1 fourth differential cell: String Host ABI

- The same source-derived checked CFG passes the exact String literal through
  the declared `intrinsic.text@1` Host ABI. Separate interpreter and Cranelift
  sessions each use an independent host instance; both hosts validate the
  function identity, argument type, and exact string contents and return length
  `21`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/string-host-abi-differential-arm64-20261123-r1/`.
  No performance data.

### V1 fifth differential cell: Boolean Host ABI

- The same source-derived checked CFG calls `intrinsic.bool@1` with `false`;
  separate interpreter and Cranelift Host instances both receive a Boolean,
  return `true`, and cause the program to return `42`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/boolean-host-abi-differential-arm64-20261123-r1/`.
  No performance data.

### V1 sixth differential cell: async task outcomes

- The same async checked CFG suspends on `fetch()`. With a successful task
  completion, both backends return `42`; with a rejected task, both propagate
  `HostFailure("fetch failed")`. After each outcome, the same interpreter and
  native sessions invoke `safe()` and return `7`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/async-task-outcome-differential-arm64-20261123-r1/`.
  No performance data.

### V1 seventh differential cell: cancellation during async suspension

- The host cancels the suspended root task while `fetch()` is awaiting an event.
  Interpreter and Cranelift must both propagate `Cancelled`; each same session
  must then call `safe()` and return `7`.
- Validation: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/async-cancellation-differential-arm64-20261123-r1/`.
  No performance data.

## Success criteria and limits

V0 passes only if the selected interpreter and Cranelift test processes both
return `42`, the native code-generation smoke passes, all processes exit zero,
and the recorded input/test identities match. Failure is retained and diagnosed
at the owning boundary. A pass opens V1; it does not accept the old P1–P7
contracts, prove full VJ semantics, select a permanent implementation language,
or claim performance improvement.

## Mature-system references

- [V8 Sparkplug](https://v8.dev/blog/sparkplug): a deliberately fast baseline
  compiler, interpreter-compatible frames, and attention to startup and
  real-world workloads.
- [V8 Maglev](https://v8.dev/blog/maglev): an intermediate SSA/CFG tier whose
  compile cost, deoptimization state, and runtime benefit are designed together.
- [PyPy architecture](https://doc.pypy.org/en/latest/architecture.html):
  meta-tracing depends on a deliberately structured interpreter/toolchain and
  is not a drop-in JIT recipe for this CFG runtime.
- [Bytecode Alliance Cranelift progress](https://bytecodealliance.org/articles/cranelift-progress-2022):
  a production-used, multi-target backend with differential testing and
  incremental compilation; this motivates evaluation, not automatic adoption.
- [Cranelift JIT module API](https://docs.rs/cranelift-jit/latest/cranelift_jit/struct.JITModule.html):
  executable-memory ownership and function lifetime must be part of the VJ
  backend/resource contract.

## V1 twenty-seventh differential cell: actual router table and one HTTP callback through a test wrapper

- The isolated source fixture copies the actual `std.httpRouter.vj` and appends
  only a test-only `serveForTest` wrapper. That wrapper calls the production
  `compileRoutes` and `dispatch` functions, captures the compiled `Router` in a
  value-mode callback closure, and calls the production `serveHttp` host ABI.
- A fake host service submits one owned `Request` DTO for `/selected`, receives
  the VJ `Response`, releases the retained callback, and completes the server
  task. Interpreter and Cranelift execute the same checked CFG with separate
  runtime/host owners. Both return `1`, observe `/selected` in the selected
  handler, and return a response whose body is `/selected`.
- Cranelift now lowers the bounded `ForEachArray` route-build loop, propagates
  handler summaries through Router captures and async task parameters, creates
  owner-managed value-mode callback closures, and enters both synchronous
  task-returning and async callback targets through compiled native entries.
  The callback is not silently routed through the interpreter in the native
  session. Callback release and task completion are checked in both runs.
- Validation: native ARM64 targeted callback/dispatch differential passed
  1/1. The compileRoute-shaped summary, finite indexed Route dispatch, and
  real-router pre-effect rejection regressions passed 1/1 each in separate
  processes. Evidence:
  `docs/plan/evidence/runtime-backend-validation/actual-http-router-compiled-dispatch-arm64-20261123-r1/`.
- Scope limits: this is not a socket/listener test and does not call the public
  `std.httpRouter.serveWithMiddleware` path; its test-only wrapper avoids the
  middleware dynamic-call graph. It does exercise the actual production
  `compileRoutes`, `dispatch`, captured Router callback shape, `serveHttp` ABI,
  one Request, and one Response. Shared-cell and function-valued captures,
  middleware composition, full VJBlog JSON/SQLite behavior, and service parity
  remain open. No performance data or GA point is claimed.
- Disposition: this directly benefits backend-service validation by exercising
  the actual finite route table and callback ownership boundary. The checked
  test makes target propagation, callback delivery, task completion, and
  callback release observable to agents without hiding unsupported behavior.
  Closure/task ABI and aggregate capture analysis add moderate core-runtime
  complexity, so the feature is restricted to bounded value-mode captures and
  static callback targets; the test-only wrapper remains in the test fixture,
  not the standard library. ARM64 differential and focused regressions are
  proportional correctness evidence, not full product acceptance.

## V1 twenty-eighth differential cell: public router serve and middleware callback

- The isolated fixture uses the public `std.httpRouter.serve` entry with the
  real `compileRoutes`, `dispatch`, `serveWithMiddleware`, and
  `composeMiddleware` implementations. An empty middleware array keeps the
  middleware behavior minimal while still exercising the public composition
  path. A fake host delivers one GET `/selected` callback and records the
  returned Response; no listener or socket is opened.
- Interpreter and Cranelift execute the same checked CFG with independent
  runtime and host owners. Both return the expected server completion value,
  select `/selected`, and produce the matching response body. The callback
  enters the compiled native target; callback release and task completion are
  checked.
- Root cause fixed: interprocedural callable-return summaries now propagate
  function targets through helper return values, allowing the result of
  `composeMiddleware(handler, middleware)` to reach the `serveHttp` callback
  argument. A related empty-target-set panic was fixed at its owning boundary:
  singleton extraction now evaluates `targets[0]` lazily instead of using
  eager `bool::then_some` argument evaluation.
- Validation: the isolated native ARM64 test
  `driver::tests::native_backend_runs_public_http_router_callback_path` passed
  1/1. Evidence, including earlier failed attempts and the passing run, is
  retained under
  `docs/plan/evidence/runtime-backend-validation/public-http-router-serve-callback-arm64-20261123-r5/`.
- Scope limits: this does not open a listener, use sockets, run the VJBlog
  JSON/SQLite workload, or establish full service parity or performance. It
  adds no GA point and does not change any GA ledger.

## V1 twenty-ninth differential cell: nonempty middleware and callable identity flow

- The public router fixture now passes a one-element `[Middleware]` array
  containing a named `passThrough(next) -> next` middleware. The fake host
  delivers one GET `/selected` request; the interpreter and Cranelift execute
  the same checked CFG with independent runtime and host owners and return the
  same completion value and response body. Callback release and server-task
  completion are observed in both runs.
- Root cause: callable-target analysis waited for every store to a loop-carried
  local to have a target set. In `composeMiddleware`, the update call returns
  its `composed` parameter, so its target depends on the same local load whose
  target analysis was waiting on that call result. The resulting cycle kept the
  handler target out of the `serveHttp` callback parameter summary.
- Fix: callable analysis records direct function-parameter returns. It closes
  an unresolved loop-carried store only when every possible callee is proven to
  return the exact local value passed to that parameter; unrelated unknown
  values remain unresolved and fail closed. Nonempty function-array literals
  now retain bounded, statically known named functions, validate their checked
  signatures, and use runtime-owned storage and checked indexing.
- Validation: the isolated native ARM64 differential passed 1/1. Its acquisition
  plan, source snapshot, run output, producer identity, result, and manifest are
  under
  `docs/plan/evidence/runtime-backend-validation/public-http-router-nonempty-middleware-array-arm64-20261123-r3/`.
  This r3 run revalidated the tightened identity summary against exact source
  snapshots; the earlier r2 passing artifact remains separately preserved. The
  prior pre-effect rejection and target-analysis diagnosis remain separately
  archived in their own module directories. No performance data or GA point is
  claimed.
- Scope remains bounded to a nonempty array of named functions with one
  pass-through middleware. Invocation of captured function-valued closures,
  multiple runtime middleware target combinations, listener/socket service
  behavior, and the VJBlog JSON/SQLite workload remain open.

## V1 thirtieth differential cell: VJBlog taxonomy route construction with captured database capability

- The isolated fixture loads the actual VJBlog workspace package and its full
  transitive static-import graph, then calls
  `publicTaxonomyRoutes(Database { token: 23 })`. It checks that all four
  production `Route` values are created under both the interpreter and
  Cranelift from the same checked CFG.
- The test host accepts the checked ABI declarations and fails on every host
  call. No database query, HTTP callback, listener, socket, JSON response, or
  service request occurs in this cell.
- Root cause fixed in the native struct ABI: a capturing closure is represented
  by a native heap handle, but nominal struct lowering labelled every
  function-typed field as `FUNCTION_ID`. The runtime then decoded the closure
  handle payload as a direct function identity and rejected the `Route.handler`
  field. The lowering now preserves the heap-handle representation for
  capturing closure fields, and native nominal structs retain those closure
  values without interning them as direct-function identities.
- Validation: the isolated native ARM64 test
  `driver::tests::native_backend_constructs_real_vjblog_taxonomy_routes_with_database_captures`
  passed 1/1; both backends returned route count `4`. The module result, exact
  source snapshots, producer identity, run output, and manifest are under
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-route-capture-arm64-20261123-r6/`.
  A second isolated module verified a captured Route handler with an earlier
  host effect: both backends returned `0`, and each independent host observed
  exactly one audit call. Its evidence is under
  `docs/plan/evidence/runtime-backend-validation/capturing-route-handler-after-host-effect-arm64-20261123-r1/`.
  These modules add no GA point or performance data.

## V1 thirty-first differential cell: captured closure field invocation

- An isolated `HandlerSlot` stores a synchronous closure that captures one
  integer, then reads and invokes it through the nominal field. The interpreter
  and Cranelift execute the same checked CFG and both return `42`.
- Root cause fixed at the owning ABI boundaries: struct-field reads re-encode
  closure references as owner-scoped heap handles, and native direct closure
  calls fetch each checked value-mode capture from the matching closure owner
  and append it to the compiled closure entry arguments. The capture helper
  validates closure code identity, capture index, and checked type before
  encoding the value.
- Validation: the isolated ARM64 test
  `driver::tests::native_backend_dispatches_capturing_closure_fields_in_nominal_structs`
  passed 1/1. Acquisition inputs, producer, command output, and manifest are in
  `docs/plan/evidence/runtime-backend-validation/capturing-closure-route-field-dispatch-arm64-20261123-r1/`.
- This proves one statically known synchronous closure with one supported
  value-mode capture. It does not establish the asynchronous VJBlog handler,
  database, JSON, listener, or service path.

## V1 thirty-second differential cell: captured Database value in handler

- The isolated fixture imports the real `std.db.Database` nominal type,
  captures `Database { token: 23 }` in a Route-shaped handler, reads the token
  inside the compiled closure, and invokes the handler through its stored array
  element. Interpreter and Cranelift both return `42` from the same checked CFG.
- Validation: the native ARM64 test
  `driver::tests::native_backend_dispatches_route_closure_with_captured_database_value`
  passed 1/1 using the repository stdlib and independent interpreter/native
  states. Its corrected input snapshot, earlier fixture-resolution failure,
  passing command output, producer identity, and manifest are under
  `docs/plan/evidence/runtime-backend-validation/captured-database-route-handler-arm64-20261123-r1/`.
- This verifies transport and read access for the Database value shape; it does
  not invoke the production VJBlog taxonomy handler or issue a database query.
  The production async handler is covered in a separate later differential;
  production SQLite and HTTP callback delivery remain open.

### V1 thirty-third differential cell: checked unit-enum values

- The native ABI now represents a checked no-payload enum by its variant index
  and lowers exhaustive matching to checked discriminant branches. Payload
  enums remain unsupported and fail closed; this change does not assign them a
  scalar representation.
- Root cause: the native value-tag classifier had no representation for enums,
  and the CFG lowerer did not handle `EnumMatch` or the unreachable exit emitted
  after an exhaustive returning match. The fix validates the checked enum's
  declaration, contiguous variant identities, and zero payloads before using
  the index; the exhaustive match's no-match edge reaches the native error
  block.
- Validation: `driver::tests::native_backend_matches_checked_unit_enum_variants`
  passed 1/1 on native ARM64. The same checked CFG returned `13` under the
  interpreter and Cranelift. The isolated acquisition is recorded in
  `docs/plan/evidence/runtime-backend-validation/unit-enum-differential-arm64-20261123-r1/`.
  This adds no GA point and no performance data.

### VJBlog workspace isolation

- The VJBlog differential helper now creates a per-test temporary workspace,
  copies the package manifest and `src` tree into it, and writes the test entry
  there. It no longer creates temporary source files under the shared
  `vjblog/tests` tree. A native ARM64 differential of the production taxonomy
  route constructor passed 1/1 after this refactor; the workspace acquisition
  is `docs/plan/evidence/runtime-backend-validation/isolate-vjblog-workspace-arm64-20261123-r1/`.

## V1 thirty-fourth differential cell: production VJBlog taxonomy handler

- The production async category handler now runs from its captured Database
  capability through the same checked CFG in a fresh interpreter state and a
  fresh Cranelift state. The isolated test stdlib and workspace are copied into
  per-test temporary directories; each backend receives a separate mock host.
- Root causes fixed in their owning Rust native-baseline boundaries: scalar
  module constants are lowered from their checked constant records, with
  mutable globals still rejected before effects; unit-enum integer
  discriminants are validated and reconstructed as typed enum values at async
  task creation; and nominal-struct storage accepts Float and enum values
  already admitted by its checked field ABI. Non-internable fields remain
  owner-scoped values rather than receiving an incorrect structural key.
- Validation: `driver::tests::native_backend_invokes_vjblog_taxonomy_handler_with_captured_database`
  passed 1/1 on native ARM64. Both backends issued two equivalent SQL calls
  with the captured token `23`, observed response status `200`, constructed
  equivalent JSON response bodies, and returned `200`. The exact command,
  producer identity, source snapshots and output are under
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-handler-invocation-arm64-20261123-r4/`.
  This adds no GA point and no performance data.
- Scope: the host is an isolated deterministic test double, not SQLite. This
  cell directly invokes the production handler; it does not deliver the
  request through `serveHttp`, open a listener/socket, or establish full
  VJBlog service parity. The next backend-service cell is one actual VJBlog
  route callback through the public router/`serveHttp` boundary with isolated
  hosts, followed by the production SQLite/service comparison.
