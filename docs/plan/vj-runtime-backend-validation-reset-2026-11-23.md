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
  Database-shaped capture), actual VJBlog taxonomy and public archive route
  construction, String ordering across all comparison operators, and production
  SQLite batch `Task<Int?>` results,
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
| Host ABI, Boolean, String values and ordering | `driver::tests::links_required_host_abi_before_running_a_checked_application`; interpreter String ordering in `execution.rs` | `driver::tests::native_backend_preserves_boolean_values_across_host_calls`; `driver::tests::native_backend_passes_string_literals_to_host_calls`; `driver::tests::native_backend_matches_string_ordering_for_all_comparison_operators`; native safepoint tests | String and Boolean host calls and all six String comparison operators now have direct same-CFG interpreter/Cranelift comparisons with independent host instances. |
| Aggregates, collections, closures, safepoints, shutdown | Interpreter tests include `execution::tests::constructs_nominal_structs_and_reads_fields_by_declaration_identity` and `execution::tests::array_for_in_preserves_order_break_continue_and_empty_exit`; cancellation/resource cases are in `execution.rs` | Same-CFG `[Int]/[String]`, nominal arrays, async function fields, Request/PathParameter Task<Response>, finite appended Route dispatch, actual `std.httpRouter.compileRoutes`/`dispatch`, a public `serve` callback through middleware composition, actual VJBlog taxonomy route construction, and the production async category handler with isolated mock database hosts. | Bounded arrays, value-mode captures, statically targeted closures, and the selected production category-handler path pass separate differentials. A separate ordinary-process workload exercises production SQLite and a real loopback HTTP listener on both Rust execution backends against the same fixed JSON contract. A separate native-value-store cell verifies limited safepoint reclamation and root retention. This remains one selected service slice, not full application parity; general GC semantics and unbounded arrays are not claimed. |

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
| Backend service | `engine/tests/cli.rs::ordinary_run_serves_vjblog_public_taxonomy_routes_with_node_equivalent_json` | VJBlog taxonomy HTTP routes; async SQLite open/query; `Route` arrays and async named handlers; `JsonValue` arrays/objects; row indexing; String response construction | Same-CFG differentials cover actual `compileRoutes`/`dispatch` and a separate production async category-handler call using isolated mock database hosts. The selected ordinary-process slice additionally covers production Rust SQLite, public `serveHttp` callback delivery, and loopback listener/socket behavior in interpreter and Cranelift builds. The broader VJBlog application and Node process comparison remain unproven. |
| Automation | `engine/tests/cli.rs::ordinary_run_uses_binary_byte_operations_and_filesystem_write`; `native_baseline_runs_binary_filesystem_workload`; `native_baseline_runs_a_fully_checked_program_through_ordinary_cli` | Bytes construction/index/slice/search/text conversion; filesystem read/write/metadata/exclusive-create/removal; symlink-aware canonicalization; CLI integer exit status and control flow | The exact same `BINARY_FILESYSTEM_PROGRAM` source passed in separate interpreter and Cranelift ARM64 processes, with the same exit result and persisted-file state. Evidence: `docs/plan/evidence/runtime-backend-validation/binary-filesystem-backend-differential-arm64-20261123-r1/` and `cli-automation-native-arm64-20261123-r1/`. This qualifies only the selected local filesystem workload, not network automation or broader CLI semantics. |

### V1 fortieth verification cell: Rust String ordering parity

- Cranelift previously lowered String `==` and `!=` only, although the
  interpreter already implements lexicographic `<`, `>`, `<=`, and `>=`. The
  actual VJBlog archive route therefore failed native preflight on a checked
  String range comparison.
- The native String helper now returns normalized ordering (-1, 0, or 1); the
  checked CFG lowering applies all six comparison operators to that result.
  This matches the Rust interpreter's String ordering and the existing C++
  `StringCompare` contract; the C++ implementation required no change.
- One isolated same-CFG ARM64 differential passed 1/1 for true and false
  outcomes across all six operators, including equality boundaries and a
  non-ASCII ordering case. Evidence is in
  `docs/plan/evidence/runtime-backend-validation/vjblog-archive-and-string-ordering-arm64-20261123-r1/`.
- This closes only this String operator gap; it adds no GA point or performance
  claim.

### V1 forty-first verification cell: VJBlog public archive HTTP routes

- The isolated ordinary-process module exercises `/api/archive`,
  `/api/archive/:year`, `/api/archive/:year/:month`, page clamping, normalized
  inputs, invalid-month rejection, production SQLite, and a loopback listener.
  Its fixture now includes the schema consumed by the real route's visibility
  predicate and archive projection. Expected JSON follows the route's current
  pagination and media-field contract.
- The same test passed 1/1 under `solution-specialized-interpreter` and
  `solution-native-baseline`, each in a separate ARM64 process with its own
  package, database, cache, child process, port, and output records. Evidence is
  in `docs/plan/evidence/runtime-backend-validation/vjblog-archive-and-string-ordering-arm64-20261123-r1/`.
- This is one selected VJBlog archive slice, not full application parity or a
  live Node.js comparison. No performance was measured and no GA point is added.

The binary-filesystem workload now has isolated interpreter and Cranelift modules using the same `BINARY_FILESYSTEM_PROGRAM` source and equivalent assertions for its persisted payload and removed exclusive-create file. Both pass on ARM64. The earlier native-only acquisition remains in the evidence archive as the first native acceptance. Its backend blockers were `Bytes` missing from local-store admission, `int?` host results lacking an owner-managed representation, and task-result decoding treating a statically tagged nullable handle with a zero payload as live. The Rust backend now boxes present optional integers in the execution-owned native-value arena, keeps `None` as the zero nullable sentinel, and recognizes that sentinel while decoding native results. C++ `bytes.byteAt` already returns canonical Null or Int and needed no change; this remains a Rust-engine differential, not a C++ product comparison. An isolated async differential also covers both present and absent `int?` task results. Evidence: [native binary-filesystem module](evidence/runtime-backend-validation/native-binary-filesystem-arm64-20261123-r1/), [interpreter/native differential](evidence/runtime-backend-validation/binary-filesystem-backend-differential-arm64-20261123-r1/), and [native Optional<Int> task module](evidence/runtime-backend-validation/native-optional-int-task-arm64-20261123-r1/). This qualifies the selected Bytes/filesystem slice only; it adds no GA point, does not qualify all filesystem automation, and makes no performance claim.

### V1 forty-third verification cell: native Bytes and nullable Int

- One isolated ARM64 Cranelift CLI process runs the real standard-library Bytes
  and filesystem workload. It checks byte indexing at present and absent
  positions, slicing, prefix/contains operations, UTF-8 text conversion,
  filesystem write/read/metadata, exclusive creation, removal, and symlink
  canonicalization. The process exited successfully and the fixture assertions
  verified the resulting bytes and cleanup.
- A second isolated ARM64 process awaits native async functions returning
  `int?`; present and absent values both pass the source-level checks. This
  covers Optional<Int> encoding through task creation, task completion, await
  resume, and result decoding.
- The Rust-only root fixes are local-store admission for `Bytes`, owner-scoped
  boxing for present Optional<Int>, typed async resume encoding, and decoding
  the zero-payload nullable handle sentinel as `None`. The corresponding C++
  Bytes host behavior already returns canonical `Null`/`Int`, so no C++ source
  change was warranted. No performance measurement or GA point is claimed.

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
  handler now pass separate same-CFG differentials. The handler and callback
  differentials use deterministic mock database and HTTP hosts. A separate
  ordinary-process taxonomy workload now exercises production SQLite and a
  loopback HTTP listener on both Rust execution backends against the same fixed
  response contract. This establishes the selected route slice only; it does
  not establish full application parity or a Node process comparison. Expand
  only from a concrete checked CFG boundary and retain pre-effect rejection for
  unsupported forms.

#### Historical captured-handler pre-effect rejection

- The first implementation rejected captured handler fields before execution.
  That result is retained as a historical baseline; it is superseded by the
  later captured-field storage and invocation differentials below.
- Validation at that revision: native ARM64 targeted test passed 1/1. Evidence:
  `docs/plan/evidence/runtime-backend-validation/route-handler-pre-effect-rejection-arm64-20261123-r1/`.
- It does not define the current captured-closure boundary or qualify the
  selected VJBlog service.

#### Current actual-router pre-effect boundary

- The current source fixture uses the real `engine/stdlib/std/httpRouter.vj`
  graph and reaches `httpRouter.serve`, but its synchronous `main` stores the
  returned `Task<void>` in a local. That local representation remains outside
  the native-baseline contract and must be rejected before entry effects. The
  Route handler field itself is supported by the later route-array and callback
  differentials; it is not the reason for this rejection.
- `driver::tests::native_backend_rejects_stored_server_task_before_filesystem_effect`
  checks the checked-CFG host boundary. The separate CLI test
  `native_baseline_rejects_stored_server_task_before_filesystem_effects` checks
  the actual launcher, current local-store diagnostic, empty child stdout, and
  absence of its filesystem marker. The isolated ARM64 CLI evidence is under
  `docs/plan/evidence/runtime-backend-validation/real-http-router-stored-task-rejection-arm64-20261123-r1/`.
- The earlier actual-router pre-effect acquisition is retained only as
  historical evidence at
  `docs/plan/evidence/runtime-backend-validation/real-http-router-callgraph-rejection-arm64-20261123-r1/`.
  The later isolated callback differentials below separately validate accepted
  Route dispatch and the public `serve` path for bounded fixtures.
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
  Int indexing only; an execution session is capped at 65,536 live array handles
  and 262,144 total Int elements. Exceeding a cap returns
  `RuntimeErrorKind::HeapHandleExhausted`. No mutation, nested/non-Int arrays,
  aggregate return, or host array arguments are qualified. This cell did not
  exercise automatic collection; the later native-value-store cell validates
  limited safepoint reclamation separately. The owner/length/session-budget
  test passed separately in its own process. The earlier pre-effect rejection evidence remains historical:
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
- Scope: nongeneric structs with up to 64 Int fields, with a limit of 65,536
  live struct handles and 262,144 total fields per session. This cell did not
  exercise collection/reclamation; limited automatic reclamation is validated
  only by the later isolated native-value-store cell. Generic, nested,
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
  Per-session live array/struct quotas apply. This cell does not exercise
  collection/reclamation; limited automatic reclamation is validated only by
  the later isolated native-value-store cell.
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
  returned Response; no listener or socket is opened. The fixture consumes the
  repository's canonical host-module catalogue without duplicate ABI specs.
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
- The fixture now binds through the canonical production host catalogue. It no
  longer appends duplicate String and router host declarations or gates the
  router binding on a copied host spec. A fresh isolated rerun passed 1/1; the
  exact source snapshot, producer, and run records are under
  `docs/plan/evidence/runtime-backend-validation/public-http-router-serve-callback-arm64-20261123-r6/`.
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
  VJBlog service parity. The next cell delivers one actual VJBlog route
  callback through the public router/`serveHttp` boundary with isolated hosts.

## V1 thirty-fifth differential cell: VJBlog taxonomy route through serve callback

- The production `publicTaxonomyRoutes` route is now exercised through the
  public `std.httpRouter.serve` path. A test-owned HTTP host delivers one
  synthetic `GET /api/categories` callback, receives and releases its response,
  then completes the server task. Interpreter and Cranelift each run in fresh
  state with separate mock hosts and the isolated VJBlog workspace and stdlib.
- Root cause fixed in the Rust Cranelift baseline: captured callable values
  were rejected at dynamic-call lowering and were not represented consistently
  across closure matching, capture loading, task creation, continuation spills,
  and nominal-struct function fields. The baseline now carries captures through
  the async task ABI, preserves function-value spill representation, and derives
  struct field tags from checked callable targets; unsupported mixed target
  sets still fail before effects. No corresponding CPP defect was implicated by
  this Rust Cranelift failure, so the CPP implementation was not changed.
- Validation: `driver::tests::native_backend_serves_vjblog_taxonomy_route_through_http_callback`
  passed 1/1 on native ARM64. Both backends built the same four-route table,
  delivered and released the callback, observed Database tokens `[23, 23]`,
  performed equivalent query calls, and returned HTTP 200 with the expected
  empty-items JSON body. The exact command, producer identity, source snapshots,
  and test output are under
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-serve-callback-arm64-20261123-r1/`.
  This adds no GA point and no performance data.
- Scope: the callback and database are deterministic test hosts; this does not
  use production SQLite, a listener/socket, or a real network. It validates the
  public router-to-callback execution path, not complete VJBlog service parity.
  The next backend-service cell is the production SQLite/service comparison.

## V1 thirty-sixth verification cell: Rust HTTP router host parity

- The production Rust `ProcessHost` now registers the same
  `intrinsic.httpRouter` ABI as the CPP host and implements route compilation
  and matching with the same immutable trie contract: method-specific roots,
  literal-over-parameter precedence, nonempty parameter segments, and stable
  first-registration behavior for equivalent patterns. `RouteIndex` is an
  opaque runtime value bound to both its checked nominal declaration and its
  owning task arena; a value from another execution instance is rejected.
- The VJBlog callback differential no longer injects a linear route-index
  stub. Its router calls now delegate to the production Rust `ProcessHost`;
  HTTP callback delivery and database queries remain deterministic isolated
  test hosts. Three process-isolated ARM64 tests passed: trie precedence and
  duplicate behavior, task-arena ownership, and the actual public VJBlog
  `/api/categories` callback path with interpreter/Cranelift equivalence.
- CPP was not changed: the inspected CPP host already exposes the matching
  ABI, immutable trie, and owner-bound native resource. This closes the Rust
  host implementation gap without duplicating a second selector. Evidence,
  source snapshots and exact test outputs are under
  `docs/plan/evidence/runtime-backend-validation/rust-http-router-host-arm64-20261123-r1/`.
  This adds no GA point, no performance data, and no full service or SQLite
  acceptance. The isolated production SQLite/service slice is covered by the
  thirty-eighth cell below; broader service coverage remains open.

## V1 thirty-seventh verification cell: Rust ProcessHost database and HTTP ABI

- The Rust ProcessHost now implements the production synchronous database query,
  transactional database batch submission, standard string intrinsics used by
  VJBlog,
  and the five-field HTTP Response shape already enforced by the CPP host.
  Synchronous database reads use SQLite `query_only` on the leased connection
  and restore it before returning it to the pool; a failed restore retires that
  connection. Rust query, execute, synchronous query, transaction statements,
  and batch statements now use the same SQLite authorizer policy as CPP:
  request SQL cannot issue transaction-control, SAVEPOINT, PRAGMA, ATTACH, or
  DETACH actions. Batch execution uses one `BEGIN IMMEDIATE` transaction;
  failed preparation, binding, execution, or commit rolls back before the
  connection can return to the pool. A focused process-isolated test confirms
  PRAGMA rejection through ordinary execute; the other denied actions are
  enforced by the same SQLite callback but are not each separate test cases.
- Process-isolated specialized-interpreter modules passed against fresh SQLite
  files: the batch module rejected an embedded `COMMIT`, rolled back both an
  authorizer rejection and a failing second statement, bound integer parameters,
  and committed a valid two-statement batch. The synchronous-read module
  returned the inserted value; a separate module confirmed that `querySync`
  rejects writes. The production taxonomy HTTP route
  integration test also passed against the five-field Response ABI.
- The test source calls `executeBatchOrNull`, whose public return type is
  `Task<Int?>`. An earlier Cranelift acquisition rejected this result before
  effects; that limitation is superseded by the isolated cross-backend batch
  verification recorded below. No CPP change was needed for this ABI path.
- Validation: ARM64 `cargo check --tests` passed for
  `solution-native-baseline`; isolated database batch and synchronous-read
  process modules passed for the `solution-specialized-interpreter` feature.
  Native-baseline process checks passed for sync-query write rejection,
  connection-configuration SQL rejection, VJBlog taxonomy routing, and
  transaction commit/rollback. Formatting and whitespace checks passed. This
  verification adds no GA point, no performance data, and no full VJBlog
  service parity claim.

## V1 thirty-ninth verification cell: execute rejects row-producing SQL before effects

- C++ `SqliteConnection::execute` checks `sqlite3_column_count` before stepping
  a statement and directs row-producing SQL to `query`. Rust SQLx `execute`
  previously stepped `INSERT ... RETURNING` successfully, creating a
  cross-backend contract mismatch.
- Rust now prepares the statement on the leased SQLite connection and checks
  result-column metadata before execution. Statements with result columns fail
  with the same `Row-producing SQL requires query` rule before the write. The
  transaction execute path applies the same check; ordinary query and batch
  paths retain their own row-handling behavior.
- The isolated ordinary execute regression passed under both
  `solution-specialized-interpreter` and `solution-native-baseline`; the test
  reopens the module-owned database and proves the row count remains zero. A
  separate specialized-interpreter module passed the transaction execute
  nullable-failure contract and committed the still-empty transaction. The
  isolated production taxonomy HTTP service test also passed under both Rust
  backends after the change.
- Exact commands, logs, source diff, and module results are under
  `docs/plan/evidence/runtime-backend-validation/sqlite-execute-row-contract-arm64-20261123-r1/`.
  CPP needed no modification because its pre-effect rejection is already at the
  correct boundary. This closes one Rust parity defect only; it adds no GA
  point, no performance data, and no broader service-parity claim.

## V1 thirty-eighth verification cell: production taxonomy HTTP service slice

- The same selected CLI integration test was run once with
  `solution-specialized-interpreter` and once with `solution-native-baseline`,
  each as a separate ARM64 Cargo test process. Each invocation creates its own
  temporary package, SQLite database, VJ cache, child VJ process, and loopback
  listener. It sends independent GET requests to `/api/tags` and
  `/api/categories`, then checks status, content type, ordering, pagination
  metadata, and the exact JSON bodies against the fixed contract.
- Both runs passed 1/1. Their commands, stdout, stderr, exit codes, and bounded
  result manifest are retained in
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-production-service-arm64-20261123-r1/`.
- This closes the production SQLite and real listener/callback gap for this
  selected route slice. The test's expected JSON is the contract fixture; it
  does not launch Node.js as a live comparison process. Other VJBlog routes,
  full application parity, performance comparison, and GC/reclamation remain
  outside this cell. It adds no GA point and no performance claim.
- After the latest native aggregate-target propagation changes, the same
  exact-filtered workload was rerun in separate specialized-interpreter and
  native-baseline ARM64 processes; both passed 1/1 with the same fixed response
  contract. Current source snapshots and results are archived in
  `docs/plan/evidence/runtime-backend-validation/vjblog-taxonomy-production-service-arm64-20261124-r2/`.

## V1 forty-second verification cell: native VJBlog feed with nullable SQL rows

- The isolated native ARM64 integration module starts the actual
  `vjblog/src/api/publicFeedRoutes` service with a private SQLite database,
  cache, source fixture, and loopback port. A GET `/api/metadata` request
  returns the exact JSON body and JSON content type, exercising the production
  router callback and `Task<[[SqlValue]]?>` result path. A second GET
  `/api/navigation` reads a page whose `nav_order` is SQL `NULL`; the response
  confirms that the nested native task result preserves payload-free
  `SqlValue::Null` through VJ conversion and JSON serialization.
- Root cause: the CPP value store reserves payload zero for nullable heap
  handles and encodes a slot as `index + 1`; the Rust store encoded slot zero
  directly. Its first heap allocation therefore collided with the null
  sentinel. Rust now uses the same slot-plus-one/generation layout, rejects a
  zero low word, and preserves the sentinel through handle tracing and reuse.
  The native baseline now supports optional single-level heap handles and the
  payload-free `SqlValue::Null` variant used by the real route. C++ required no
  change because its existing implementation already satisfied the shared
  contract.
- Validation on ARM64: the isolated real Feed HTTP module, the interpreter vs
  Cranelift nullable nested-array task differential, and the first-handle
  sentinel unit test each passed 1/1. `cargo fmt --check` and `git diff --check`
  passed. Exact commands, outputs, and source snapshots are retained under
  `docs/plan/evidence/runtime-backend-validation/vjblog-feed-native-nullable-sql-rows-arm64-20261123-r1/`.
- This verifies only the metadata and navigation routes plus nullable SQL/task
  representation; it does not establish all Feed routes, full VJBlog
  compatibility, or any
  performance improvement. It adds no GA point and no performance claim.

## V1 forty-fourth verification cell: lazy Optional<Int> coalescing parity

- The C++ checked-CFG lowering evaluates the right operand only when the
  optional is absent. Rust CFG lowering previously emitted both operands before
  a generic `Binary` instruction, so fallback effects ran eagerly in both the
  interpreter and Cranelift. The mismatch belonged at the shared checked-CFG
  construction boundary, not in either backend's service layer.
- Rust CFG construction now lowers `??` to an explicit null test, Some-only
  `OptionalUnwrap`, None-only fallback block, and typed Phi merge. The
  interpreter unwraps the value directly. Cranelift unwraps heap optionals
  without changing their handle representation and decodes Optional<Int>
  through the execution-owned native value arena. CFG artifact and compiler ABI
  versions advance together so cached eager-coalesce artifacts are rejected.
- Separate isolated ARM64 modules passed 1/1 under `solution-specialized-interpreter`
  and `solution-native-baseline`. Each module verifies a present byte returns
  `90` without invoking fallback and an absent byte invokes its fallback once,
  returns `41`, and creates its own exclusive marker file. Commands, terminal
  output, source snapshots, and manifests are archived in the corresponding
  `interpreter-optional-int-coalesce-arm64-20261123-r1/` and
  `native-optional-int-coalesce-arm64-20261123-r1/` evidence directories.
- C++ already has the intended lazy branch semantics, so it required no code
  change. This closes only this coalescing behavior; it adds no GA point, no
  performance measurement, and no claim of complete optional-type support.

### V1 forty-fifth verification cell: native-value reclamation and root safety

- Root cause: the C++ value store already had mark/prepare/sweep collection,
  while Rust's `NativeValueStore` contained an unconnected sweep operation.
  Rust therefore held native arrays, bytes, structs, and enums until session
  teardown, making live-value quotas behave like cumulative allocation quotas
  in long-running native sessions.
- Rust now runs a bounded pressure sweep at published native safepoints,
  reclaims each value kind through its owner store, and releases the matching
  live-resource counters. Task continuations and currently active native
  frames contribute roots. Resume encoding itself does not initiate collection:
  a native activation can be temporarily moved out of `TaskArena`, so its
  scheduler caller publishes that activation's roots before a due sweep.
- Four separate ARM64 test processes passed 1/1 each: active helper roots stay
  alive through the safepoint, suspended continuation handles keep captured
  closure cells alive, reclaimed values release array/bytes/struct/enum live
  budgets, and a 66,000-iteration array workload completes in one long-lived
  session rather than exhausting the 65,536-handle cap. Interpreter
  `cargo check --tests` also passed on the same ARM64 target.
- Exact commands, per-process stdout/stderr/exit codes, source snapshots,
  target identity, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/native-value-store-safepoint-sweep-arm64-20261123-r1/`.
  This qualifies only the stated native-value pressure-reclamation paths. It
  does not establish general GC correctness, full C++/Rust parity, GA status,
  or performance; it adds no GA point and no performance claim.

### V1 forty-sixth verification cell: actual-router unsupported-local rejection

- The actual standard-library router source creates a route with an async
  handler and calls `serve`, while the synchronous entry stores the resulting
  `Task<void>` in a local. The unsupported local is rejected before the
  test-owned filesystem marker is created; stdout remains empty and stderr
  identifies the current native-baseline local-store boundary.
- The ARM64 native-baseline CLI module passed 1/1 in its own process. Its exact
  command, separate stdout/stderr/exit status, target identity, and source
  snapshots are in
  `docs/plan/evidence/runtime-backend-validation/real-http-router-stored-task-rejection-arm64-20261123-r1/`.
- This preserves fail-closed behavior for this specific local representation;
  it does not reject the supported Route handler field or the separately
  validated public callback path. It adds no GA point, no performance data, and
  no broader route or service claim.

### V1 forty-seventh verification cell: binary filesystem interpreter/Cranelift differential

- Both tests execute the same immutable `BINARY_FILESYSTEM_PROGRAM` source in
  separate ARM64 Cargo processes with isolated packages, seed trees, caches,
  symlinks, and outputs. The source checks byte indexing, slicing, searching,
  UTF-8 conversion, file write/read/metadata, exclusive creation, removal, and
  canonicalized paths through a symlink. Both tests require exit status zero,
  persisted `payload.bin` bytes exactly `ABCD`, and absence of
  `exclusive.bin` after cleanup.
- The specialized interpreter and native-baseline modules each passed 1/1.
  Commands, per-process logs and exit codes, source snapshots, target identity,
  and hashes are retained in
  `docs/plan/evidence/runtime-backend-validation/binary-filesystem-backend-differential-arm64-20261123-r1/`.
- This closes one local filesystem automation differential in the Rust engine.
  It does not compare the C++ product, establish full filesystem parity, or
  cover network automation. No GA point or performance claim is added.

## Cross-scope correctness repair: `removeFile` entry semantics

- The C++ runtime previously called `rmdir` after file removal failed. That
  could delete an empty directory, and a missing path returned false despite
  the public Rust standard-library contract treating it as successful removal.
- The C++ runtime now delegates to one owning helper that removes only regular
  file entries and symbolic-link entries, treats missing paths as success,
  rejects empty/NUL-containing paths, and distinguishes a non-file result from
  an operating-system failure. The ABI wrapper sends operating-system failures
  through the existing structured filesystem error path.
- The Rust host now inspects the directory entry itself instead of following a
  symlink before deletion. It returns false for directories and other
  non-file entries, removes symlinks without touching their targets, treats
  missing paths as success, and continues to propagate operating-system
  failures. Its host path boundary rejects empty and NUL-containing paths.
- ARM64 evidence is isolated by implementation: the C++ helper module and
  guarded product build are recorded in
  [C++ removeFile evidence](evidence/runtime-backend-validation/cpp-remove-file-contract-arm64-20261124-r1/);
  the exact Rust unit selection uses its own Cargo target directory and is
  recorded in
  [Rust removeFile evidence](evidence/runtime-backend-validation/rust-remove-file-contract-arm64-20261124-r1/).
  Both behavior modules passed, and the guarded C++ build exited zero.
- This repairs only the shared file-removal behavior. It does not claim full
  C++/Rust runtime parity, add a V1 completion point, change GA status, or make
  a performance claim.

### `exists` missing-path classification

- The Rust host returns `false` when a path is missing or a parent component
  is not a directory. The C++ checked filesystem entry previously returned
  `false` only for `ENOENT` and surfaced `ENOTDIR` as an error, despite both
  cases meaning that the requested path cannot exist.
- The C++ checked entry now classifies both `ENOENT` and `ENOTDIR` as absent.
  The Rust implementation already had this behavior and required no change.
- The guarded native ARM64 C++ build passed after the change. This is a narrow
  error-classification repair; it adds no V1 completion point and makes no
  broader parity or performance claim.

### Revalidation after aggregate iteration-load propagation

- The production public-router callback differential was rerun after the
  latest native-baseline aggregate iteration-load propagation change. Its
  isolated ARM64 process passed 1/1: interpreter and Cranelift completed the
  same checked CFG, returned matching results, and satisfied callback release
  and server-task completion assertions.
- The acquisition plan, 16 byte-verified source snapshots, separate stdout and
  stderr logs, module result, and test-binary SHA-256 are retained in
  `docs/plan/evidence/runtime-backend-validation/actual-router-target-propagation-arm64-20261124-r1/`.
  The stable ARM64 Cargo target cache remained below its declared 5 GiB budget.
- This revalidates existing public-router callback coverage; it adds no V1
  coverage cell, GA point, performance data, listener/socket coverage, or
  broader service-parity claim.

### Shared directory-creation result semantics

- The two C++ directory-creation entry points had opposite result bugs:
  `std.fs.mkdir` reported failure when the target directory already existed,
  while `io.mkdir` treated every `EEXIST` entry, including a regular file, as
  success. Rust `std.fs.createDirectory` already returns true for an existing
  directory and false for an existing non-directory entry.
- Both C++ entry points now use one helper that reports success only when the
  target is a directory after the operation. `std.fs.mkdir` and `io.mkdir`
  both pass the VJ string's explicit length, preventing an embedded NUL from
  truncating the requested path. This preserves idempotent directory creation,
  rejects existing files and invalid paths, and matches the Rust host's
  empty/NUL path rejection. Rust behavior required no implementation change.
- Independent C++ helper and Rust filesystem-runtime modules each passed 1/1
  in separate processes with separate temporary roots. The C++ module proves
  NUL input does not create a truncated prefix; the Rust module proves invalid
  paths are rejected before directory creation. The updated `io.mkdir`
  translation unit compiles with the length-preserving wrapper. The earlier
  guarded-build attempt stopped because Zig reported
  `build.zig:1:1: error: file contents changed during update`. The test-module
  migration also edits `build.zig`, so it could have overlapped that build;
  the diagnostic does not identify which process changed the file. Once the
  worktree stabilized, the guarded ARM64 product build passed via
  `scripts/maintenance/vj_build.sh`; it produced the checked standard-library
  program and semantic pack with exit status 0. This validates the current
  build graph and product compilation, not runtime behavior of `io.mkdir`.
  The focused acquisition plans, source snapshots, logs, and binary identities
  are retained in the separate
  `cpp-create-directory-contract-arm64-20261124-r3/` and
  `rust-create-directory-contract-arm64-20261124-r3/` evidence directories.
- This is a narrow shared contract repair. It adds no runtime-backend V1 cell,
  GA point, performance data, or full-language parity claim.

### C++ filesystem existence path length

- The legacy C++ `_fs_exists` entry passed `VjNativeString::chars` directly to
  `stat`, so an embedded NUL could make a path for an existing prefix return
  true. The Rust host resolves paths from the full string and rejects empty or
  NUL-containing inputs before checking existence.
- C++ now validates the path against its explicit byte length before `stat`.
  The isolated ARM64 module verifies a real directory is found while an
  embedded-NUL path sharing that directory's prefix and an empty path are
  rejected. The production native-filesystem translation unit compiles with
  the change. The Rust implementation already had the matching input guard,
  so no Rust source change was needed.
- Evidence is in
  `docs/plan/evidence/runtime-backend-validation/cpp-exists-entry-contract-arm64-20261124-r1/`.
  This closes only the C++ exists-path truncation issue; it adds no V1 cell,
  GA point, performance data, or broader filesystem-parity claim.

### C++ filesystem path and byte-content boundaries

- The same length-loss defect existed in the legacy C++ filesystem entry
  points for file reads, metadata queries, copies, renames, absolute-path
  resolution, and file writes. Directory listing also copied overlong input
  into a fixed buffer and could operate on a truncated prefix. Plain and
  checked C++ filesystem APIs now share the same nonempty, exact-length path
  contract before native path operations, and listing rejects overlong paths
  instead of truncating them.
- Write content is length-delimited data, not a C-string path. Synchronous,
  asynchronous, and handle-based write paths now preserve embedded NUL bytes;
  path validation remains strict. This matches Rust's `resolve_path` guard and
  byte-oriented `write_bytes` implementation, so no Rust source change was
  required.
- The independent directory-creation and exists modules pass, and both
  production C++ translation units compile in the isolated ARM64 acquisition
  at
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-path-and-write-contract-arm64-20261124-r2/`.
  After unifying the remaining checked/plain path call sites, the current
  `vj_native_fs.cpp` translation unit also passes an isolated ARM64
  syntax-only compile at
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-path-contract-tu-arm64-20261124-r6/`.
  The removeFile module passes its isolated ARM64 run at
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-remove-entry-contract-arm64-20261124-r2/`.
  The independent write/append module, including NUL path rejection and NUL
  content preservation, passes in
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-write-entry-contract-arm64-20261124-r3/`.
  The isolated Rust byte-write parity test passes in
  `docs/plan/evidence/runtime-backend-validation/rust-filesystem-nul-content-arm64-20261124-r1/`;
  it confirms the existing Rust implementation preserves the same payload
  bytes without requiring a Rust implementation change.
  The guarded ARM64 product build now succeeds after the test/build graph
  stabilized. The generated `bin/vj` starts and reports `vjlanguage v1.0.0-rc.1`;
  its binary hash matches the build input receipt. The build and startup record
  is in
  `docs/plan/evidence/runtime-backend-validation/cpp-filesystem-guarded-product-build-arm64-20261124-r1/`.
  This verifies product build integration, not execution of the filesystem
  workload or broad filesystem parity.
- This is a C++ path and content boundary repair only. It adds no V1 cell,
  GA point, performance data, or full-language parity claim.

### C++ `absolutePath` preserves lexical path semantics

- `std.fs.absolutePath` is documented to make a path absolute without resolving
  symlinks; `std.fs.canonicalize` is the separate API that resolves symlinks
  and requires the target to exist. The C++ implementation previously called
  `realpath` and then `weakly_canonical`, so an existing symlink could change
  the meaning of `..` and non-existent paths could take a different fallback.
- C++ now joins relative paths to the current directory and applies lexical
  normalization only. Rust `filesystem_runtime::absolute_path` already uses
  this contract; its implementation is unchanged.
- The isolated ARM64 module first passed 1/1 with 6/6 assertions, then passed
  again on the current worktree with 1/1 case and 8/8 assertions. The current
  module also checks trailing-separator normalization. The updated production
  `vj_native_fs.cpp` translation unit passed an ARM64 syntax-only compile.
- The current `build/tests/doctest.zig` differs from the initial acquisition
  snapshot only in the macOS `secure_random` framework configuration; the
  filesystem target is unchanged. The current-worktree revalidation and its
  exact source snapshot are in
  `evidence/runtime-backend-validation/cpp-absolute-path-contract-arm64-20261124-r2/`;
  the initial acquisition remains in the `-r1` directory.
- Rust's independent trailing-separator module passed 1/1 on ARM64 in
  `evidence/runtime-backend-validation/rust-absolute-path-trailing-separator-arm64-20261124-r1/`.
  This closes one C++/Rust filesystem contract mismatch. The C++ isolated
  module contributes its own GA module point; the Rust unit test is separate.
  This adds no V1 coverage cell, performance result, or full product-runtime
  acceptance.

### C++ `readText` rejects malformed UTF-8 at the filesystem boundary

- The Rust filesystem owner converts file bytes with `String::from_utf8` and
  reports `InvalidData`. The C++ native filesystem helper previously returned
  the raw bytes as `std::string`, deferring rejection to the later VJ string
  constructor. That let an invalid text value cross the filesystem result
  boundary and gave the helper different failure semantics from Rust.
- C++ now validates the completed text buffer in the native filesystem helper
  and returns `illegal_byte_sequence` before publishing malformed text. Valid
  UTF-8 is returned unchanged. Rust production behavior already matched the
  contract and needed no implementation change.
- The independent C++ module passed 1/1 case with 9/9 assertions. The
  independent Rust test passed 1/1 and verified `InvalidData`. Evidence:
  `evidence/runtime-backend-validation/cpp-read-text-invalid-utf8-arm64-20261124-r1/`
  and `evidence/runtime-backend-validation/rust-read-text-invalid-utf8-arm64-20261124-r1/`.
- The C++ module contributes its own GA module point. This adds no V1 coverage
  cell, performance result, or whole-runtime acceptance claim.

### C++ `writeBytesNew` removes a partial file after write failure

- The C++ exclusive-create path previously returned the write error but left
  the newly created, partially written destination in place. A retry then saw
  that stale file and returned the ordinary "already exists" result. Rust's
  `write_bytes_new` already removes the destination after a failed `write_all`.
- C++ now arms an owning path-cleanup guard immediately after `O_EXCL`
  creation and disarms it only after all writes and `close` succeed. The same
  guard keeps private-replacement temporary-file cleanup tied to its owner.
  Rust behavior is already consistent, so its implementation did not change.
- The isolated native ARM64 module forced `RLIMIT_FSIZE` to zero, ignored
  `SIGXFSZ`, and verified both the write error and absence of the partial
  destination. It passed 1/1 case with 6/6 assertions. The source snapshots,
  command, module result, and target identity are in
  `evidence/runtime-backend-validation/cpp-write-bytes-new-failure-cleanup-arm64-20261124-r1/`.
- This repairs one cross-language filesystem failure contract. The C++
  isolated module contributes its own GA module point; it adds no V1 coverage
  cell, performance result, or broader parity claim.

### C++ and Rust `createDirectory` existing-file result

- The Rust implementation returns `false` when the path already names a
  regular file. The C++ component host previously converted the same case to
  an `EEXIST` host error. Its post-`EEXIST` recheck also needed to distinguish
  a newly created directory from a newly created non-directory entry.
- C++ now returns the directory predicate for an entry observed after
  `EEXIST`, and returns `false` for an already existing non-directory. Rust
  now uses that same predicate after `AlreadyExists`, making the result
  independent of whether the entry existed before the first metadata query or
  appeared while directory creation was in progress. Other metadata failures
  still propagate.
- The independent C++ component-filesystem module and Rust runtime module each
  passed on ARM64, one test process per implementation; each verified the
  existing file was preserved and reported false. Evidence is in
  `evidence/runtime-backend-validation/cpp-native-create-directory-existing-file-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/rust-create-directory-idempotence-arm64-20261124-r1/`.
- This aligns one synchronous filesystem result contract. The C++ isolated
  module contributes its own GA module point; the Rust test remains an
  independent correctness check. No V1 coverage cell, performance result, or
  broader parity claim is added.

### C++ component `removeFile` operates on the directory entry

- The Rust and public `std.fs.removeFile` contracts remove regular files and
  symbolic-link entries, including links to directories; a real directory
  remains in place and returns `false`. The C++ component filesystem helper
  used `stat`, which follows links, and returned an error for a link to a
  directory.
- C++ now uses `lstat` for removal classification, unlinks regular-file and
  symbolic-link entries, and returns `false` for other entry types. Other
  filesystem metadata queries continue to follow links. Rust already matched
  the contract and required no source change.
- Separate isolated ARM64 C++ and Rust modules passed. They verify regular
  file removal, real-directory preservation, and removal of symlinks to both
  files and directories without touching their targets. Evidence:
  `evidence/runtime-backend-validation/cpp-native-remove-file-symlink-entry-arm64-20261124-r1/`
  and
  `evidence/runtime-backend-validation/rust-remove-file-entry-contract-current-arm64-20261124-r1/`.
- This aligns one component-host filesystem contract. The C++ isolated module
  contributes its own GA module point. No V1 coverage cell, performance result,
  or broader parity claim is added.

### C++ and Rust filesystem scope replacement ownership

- The failure was path-based cleanup ownership surviving a file generation
  change. A cancelled scope could retain a path after another mutation removed
  its file and a later exclusive create installed a replacement at the same
  path. Rust's synchronous `std.fs` mutations bypassed the async ownership
  ledger and its synchronization; C++ also needed to discard stale records
  when exclusive creation established a new file generation.
- Both implementations now serialize mutating operations and cancellation
  cleanup through 64 path-lock stripes, so unrelated paths do not share one
  global filesystem lock. Rust synchronous `writeBytes`, `writeBytesNew`, and
  `removeFile` use the same resources and path locks as async filesystem
  operations. Successful removal, atomic private replacement, and exclusive
  creation clear stale ownership records before the new generation is tracked.
  C++ uses the same ownership invalidation on remove, private replacement, and
  exclusive creation. If C++ cannot record ownership after creating a file, it
  removes that file before reporting failure.
- The Rust isolated ARM64 regression passed 1/1. The final C++ native ARM64
  `filesystem-scope-replacement` module passed 1/1 with 306/306 assertions; its
  fixed host-linker prerequisite passed 1/1 with 13/13 assertions. The final
  source-matched records are `evidence/runtime-backend-validation/rust-filesystem-scope-replacement-arm64-20261124-r3/`
  and `evidence/runtime-backend-validation/cpp-filesystem-scope-replacement-arm64-20261124-r5/`.
- The C++ runner reports the selected isolated module's own +1 point. The Rust
  test adds no score. This validates only the scoped ownership replacement
  behavior; it does not establish full C++/Rust filesystem parity, add a V1
  coverage cell, or provide performance evidence.

## V1 forty-eighth verification cell: SQLite batch `Task<Int?>` across Rust backends

- The isolated CLI module executes production `executeBatchOrNull` against a
  fresh SQLite file. It checks rejection and rollback of transaction-control
  SQL, rollback after a failing statement, and commit of a valid two-statement
  batch with the returned nullable row count consumed by the caller.
- The same module passed 1/1 in separate native ARM64 processes under
  `solution-specialized-interpreter` and `solution-native-baseline`. This
  confirms the current Cranelift task-resume path correctly carries the
  `Optional<Int>` result; the older pre-effect rejection is no longer current.
  Commands, outputs, producer identity, source snapshots and hashes are in
  `docs/plan/evidence/runtime-backend-validation/rust-database-batch-optional-int-arm64-20261124-r1/`.
- This closes only the SQLite batch and nullable task-result slice. It adds no
  GA point, performance data, C++ parity claim, or full database/service
  acceptance.

## V1 forty-ninth verification cell: SQLite batch trailing-comment parity

- Root cause: C++ `SqliteConnection::compile` accepts SQLite trivia after one
  prepared statement (ASCII whitespace, extra semicolons, `--` line comments,
  and `/* ... */` block comments), then rejects any second statement before
  effects. Rust `execute_statement` previously rejected every non-whitespace
  tail. Consequently a valid batch accepted by C++ failed on the Rust runtime.
- The Rust parser now consumes only the same trailing trivia categories and
  rejects any remaining SQL before binding or stepping the statement. C++ was
  already enforcing the intended contract; its isolated regression test pins
  that behavior rather than changing the production parser.
- The isolated C++ module passed 1/1 with 8/8 assertions. The Rust
  `executes_atomic_database_batches` module passed 1/1 in separate ARM64
  `solution-native-baseline` and `solution-specialized-interpreter` processes.
  It commits statements with both comment forms, rejects a second statement
  without effects, and retains rollback checks for denied transaction-control
  SQL and failed batches.
- Commands, separate stdout/stderr, exact source snapshots and SHA-256 manifest
  are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-batch-trailing-comments-arm64-20261124-r1/`.
- This closes only SQLite batch tail parsing for these three execution paths.
  It does not establish full database/service parity, performance, or overall
  GA completion.

## V1 fiftieth verification cell: SQLite batch cancellation parity

- Root cause: C++ database workers propagate each request's cancellation flag
  into SQLite's progress and busy handlers and check it between batch statements
  and before commit. Rust batch host calls previously submitted no cancellation
  scope, so cancellation could leave SQLite work running and allow a batch to
  commit after its task was cancelled.
- Rust now carries the host task's weak cancellation scope through the service
  command into the SQLite batch owner. The owner installs per-operation SQLite
  progress and busy handlers, checks cancellation before statements and commit,
  clears handlers before rollback, and retires a connection if handler or
  rollback cleanup cannot restore a reusable state. The callback context has a
  stable heap address for its complete registered lifetime.
- The C++ component database test fixture was missing the `StringArray` node
  required by the current database host contract. Adding that contract type
  lets the isolated cancellation module construct the current signature graph.
- Six independent ARM64 processes passed: the cancellation-and-rollback unit
  module and atomic-batch regression module under both Rust
  `solution-native-baseline` and `solution-specialized-interpreter`, plus two
  C++ modules. `active_batch_cancellation` exercises the actual
  `DbExecuteBatchOrNull` API (83/83 assertions), and `active_write_cancellation`
  verifies execute and `RETURNING` cancellation (394/394 assertions). The batch
  test interrupts SQLite, rolls back all writes, and queries the surviving
  connection; the transaction test discards cancelled uncommitted rows, preserves
  unrelated work, and reuses its surviving connection.
- Commands, separated outputs, module results, immutable source snapshots, and
  their SHA-256 manifest are in
  `evidence/runtime-backend-validation/sqlite-batch-cancellation-arm64-20261124-r1/`.
- This closes only the SQLite batch cancellation and rollback slice. It adds no
  V1 coverage cell, performance result, full database/service parity claim, or
  GA completion.

### C++/Rust ordinary SQLite operation cancellation

- Root cause: C++ workers install the operation's cancellation flag in SQLite's
  progress/busy handlers. Rust batch operations already carried a cancellation
  scope, but ordinary asynchronous query/execute host commands dropped the
  caller's scope before reaching the SQLite connection. A cancelled task could
  therefore leave a long query or write running.
- Rust now carries the current task scope through each ordinary asynchronous
  query/execute command and installs a SQLite progress handler for the statement
  lifetime. The handler is removed before the connection returns to the pool;
  the connection is retired if cleanup fails. A statement that completed
  successfully before cancellation remains successful, avoiding a false
  failure report after a committed write.
- Two isolated ARM64 Rust modules passed independently: cancellation interrupts
  a recursive write without committing rows, and cancellation interrupts a
  recursive query while the same connection remains usable for a follow-up
  query. C++ source already contains the corresponding operation-scoped
  cancellation handler; no C++ source was changed for this slice.
- Commands, Rust and C++ source snapshots, and SHA-256 manifests are recorded
  in `evidence/runtime-backend-validation/rust-sqlite-write-cancellation-arm64-20261124-r1/`
  and `evidence/runtime-backend-validation/rust-sqlite-query-cancellation-arm64-20261124-r1/`.
- This closes only ordinary asynchronous SQL query/execute cancellation
  propagation in Rust. Synchronous queries and explicit transaction lifecycle
  operations are outside this slice. It adds no performance result, V1
  coverage cell, or GA point.

### C++/Rust SQLite lock-wait cancellation

- Root cause: SQLite does not invoke its statement progress callback while a
  statement is waiting for a locked database. The Rust query/execute path had
  propagated cancellation and installed a progress callback, but a blocked
  write still waited for the configured busy timeout. Before the fix, the
  isolated ARM64 module took 5.238901042 seconds after cancellation was sent
  25 ms into the wait.
- Rust now installs an operation-scoped SQLite busy handler alongside the
  progress callback under the same locked connection handle. The handler uses
  the same cancellation scope, bounds its backoff by the configured 5-second
  timeout, and retains callback state until both handlers are removed. Pool
  lease entry clears stale handlers before the connection is reused; failed
  cleanup retires the connection. C++ already uses the operation cancellation
  scope in its SQLite busy handler, so no C++ source change was needed.
- Two independent ARM64 modules passed: the blocked write returned within the
  correctness bound of 500 ms, completed in 0.04 seconds, and left no row
  behind; a separate pooled-connection module confirmed that abandoned
  cancellation handlers are cleared before the next query. Evidence and source
  snapshots are in
  `evidence/runtime-backend-validation/rust-sqlite-busy-cancellation-arm64-20261124-r1/`.
- This closes only cancellation during ordinary SQLite lock waits. It is a
  correctness bound, not a performance result; it adds no V1 coverage cell,
  GA point, or full database/service parity claim.

### C++/Rust SQLite transaction-operation cancellation

- Root cause: transaction host calls obtained the caller task's cancellation
  scope, but the Rust host-service commands dropped it. C++ keeps the operation
  cancellation token through SQLite worker execution and retires a transaction
  whose operation is cancelled.
- Rust now carries the scope through transaction begin/query/execute/finish.
  Query and execute install the operation-scoped busy/progress handlers and
  roll back/remove the transaction capability when cancellation is observed.
  Commit uses the busy handler so a lock wait is interruptible; an interrupted
  SQLx transaction schedules rollback when it is dropped. Explicit rollback
  still runs as cleanup after cancellation, then reports the canceled task.
  C++ already implements the corresponding operation-token behavior; no C++
  source change was needed.
- A published transaction capability is now owned by the cancellation scope
  that created it. The host-service runtime periodically removes and rolls back
  transactions whose owner scope was cancelled or released, closing the gap
  between successful begin publication and the interpreter accepting its task
  completion.
- Twelve independent ARM64 processes passed: pool-wait cancellation for query
  and transaction begin, owner cancellation and release after transaction
  publication, commit cancellation during a reader-lock wait, and rollback
  after cancellation; each module ran under `solution-native-baseline` and
  `solution-specialized-interpreter`. Pool-wait cancellation returned before
  the only in-memory connection was released and left no published transaction.
  The owner-scope cases removed the capability and rolled back pending writes.
  Commit cancellation returned within 500 ms and left the uncommitted row
  absent; explicit rollback still released transaction state after cancellation.
  The transaction DDL row-count regression also passed in both configurations.
  Evidence and before/after source snapshots are in
  `evidence/runtime-backend-validation/rust-sqlite-transaction-lifecycle-cancellation-arm64-20261124-r1/`.
- Scoped query, execute, batch, and transaction-begin operations now observe
  cancellation while waiting for pool capacity using a 25 ms poll interval.
  Owner-scope cleanup runs on a 100 ms service maintenance tick, so abandoned
  transactions are rolled back asynchronously rather than at the exact
  cancellation instruction. Full transaction parity, performance, and broader
  service parity remain unproven; this adds no V1 coverage cell or GA point.

### C++/Rust SQLite affected-row count boundary

- Root cause: SQLx's `rows_affected()` delegates to SQLite's
  `sqlite3_changes()`, which reports the previous DML count after statements
  such as `CREATE INDEX`. C++ already compares `sqlite3_total_changes64()`
  before and after execution and returns zero when the total did not change.
- Rust now uses the same before/after total-change test for both ordinary and
  transaction execution, while retaining SQLx's direct affected-row result
  when SQLite reports a change.
- The isolated C++ `sqlite_execute_reports_no_stale_changes_for_ddl` module
  passed 1/1 with 4/4 assertions. The isolated Rust
  `database_runtime::tests::execute_and_transaction_report_zero_for_ddl_after_row_changes`
  test passed 1/1 under both `solution-native-baseline` and
  `solution-specialized-interpreter`; it checks ordinary and transaction DDL
  after a successful insert.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-execute-row-count-arm64-20261124-r1/`.
  This closes one SQLite row-count mismatch only; it adds no V1 cell, GA point,
  performance result, or full database parity claim.

### C++/Rust SQLite non-finite parameter boundary

- Root cause: Rust `bind_parameter` rejected non-finite `SqlValue.Float` values,
  but the lower-level Rust batch binder passed them to SQLite. C++'s shared
  SQLite binder also passed NaN and infinities through. SQLite may coerce NaN
  to SQL NULL, making the same input produce a different observable outcome.
- C++ now rejects non-finite doubles in the shared SQLite bind boundary with
  `SQLITE_MISMATCH`, before stepping the statement. Rust's batch binder applies
  the same finite-value rule already used by its single-statement host path.
- The independent C++ `sqlite_rejects_nonfinite_float_parameters_before_effects`
  module passed 1/1 with 17/17 assertions. It verifies NaN and both infinities
  are rejected by execute and query, the failed writes add no rows, a finite
  float still succeeds, and the connection remains usable.
- The independent Rust
  `database_runtime::tests::batch_rejects_nonfinite_float_parameters_without_effects`
  test passed 1/1 under both `solution-native-baseline` and
  `solution-specialized-interpreter`, each in its own ARM64 process. It verifies
  all three non-finite values are rejected and leave the table empty.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-nonfinite-float-parameters-arm64-20261124-r1/`.
  This closes one cross-language SQLite parameter contract mismatch only; it
  adds no V1 cell, GA point, performance result, or full database parity claim.

### C++/Rust SQLite single-statement execution boundary

- Root cause: the C++ SQLite connection prepares one statement and rejects a
  non-trivia tail before executing it. Rust's query paths preflighted only the
  first statement's result shape, while SQLx can execute the remaining
  semicolon-separated statements from the same query string. A request could
  therefore mutate the database in Rust where the corresponding C++ request
  was rejected.
- Rust now checks SQLite's `sqlite3_prepare_v3` tail before any query or execute
  path proceeds. It accepts only the same trailing whitespace, semicolons, and
  SQL comments accepted by the C++ connection, finalizes the preflight statement,
  and rejects a second statement before effects. This is shared by ordinary,
  synchronous, and transaction query/execute paths.
- The isolated C++ `sqlite_query_rejects_second_statement_before_effects`
  module passed 1/1 with 6/6 assertions and confirmed the second statement did
  not delete the existing row. Four independent Rust modules passed under both
  `solution-native-baseline` and `solution-specialized-interpreter`; they cover
  ordinary execute, query, synchronous query, and transaction query rejection.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-single-statement-parity-arm64-20261124-r1/`.
  This closes the single-statement boundary for these SQLite entry points only;
  it adds no V1 cell, GA point, performance result, or full database/service
  parity claim.

### C++/Rust SQLite empty and NUL SQL input boundary

- Root cause: the Rust preflight treated empty or NUL-containing SQL as if it
  had no result columns. SQLx accepts a no-statement query as an empty operation,
  while its SQLite parser can observe a valid prefix before an embedded NUL.
  C++ rejects empty, NUL-containing, and comment-only SQL before execution.
- Rust now rejects empty and NUL-containing input before SQLite preparation and
  rejects successful preparation that produces no statement. Syntax errors
  remain delegated to SQLx for its normal diagnostic.
- The isolated C++ `sqlite_rejects_sql_without_a_statement` module passed 1/1
  with 7/7 assertions, and `sqlite_rejects_nul_sql_before_effects` passed 1/1
  with 6/6 assertions. Rust equivalents passed 1/1 under both
  `solution-native-baseline` and `solution-specialized-interpreter`, each in
  its own ARM64 process. The NUL case proves a valid INSERT prefix is not
  applied.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-empty-and-nul-sql-arm64-20261124-r1/`.
  This closes only these SQLite input-validation mismatches; it adds no V1 cell,
  GA point, performance result, or full database/service parity claim.

### C++/Rust SQLite foreign-key enforcement

- Root cause: SQLx enables SQLite foreign-key enforcement by default, while
  SQLite itself defaults it off and the C++ connection setup did not override
  that default. Identical inserts into a schema with a foreign key therefore
  had different outcomes across backends.
- C++ now enables and verifies `PRAGMA foreign_keys=ON` before installing the
  request authorizer. Rust explicitly enables the same setting in its
  `SqliteConnectOptions`, keeping the contract independent of SQLx defaults.
- The isolated C++ `sqlite_enforces_foreign_keys_for_each_connection` module
  passed 1/1 with 10/10 assertions. The Rust equivalent passed 1/1 under both
  `solution-native-baseline` and `solution-specialized-interpreter`, in
  separate ARM64 processes. Each backend rejects an orphan child row without
  mutation, then accepts it after inserting the parent.
- Commands and immutable source snapshots are recorded in
  `docs/plan/evidence/runtime-backend-validation/sqlite-foreign-key-enforcement-arm64-20261124-r1/`.
  This closes one connection-configuration mismatch only; it adds no V1 cell,
  GA point, performance result, or full database/service parity claim.

### C++/Rust filesystem ownership identity across path aliases

- A tracked file generation could be removed through one spelling (`sub/../file`) and recreated through another (`file`). The old cancellation record still referred to the first spelling, so cancelling its creator scope could unlink the replacement. The same path-string identity bug existed in both filesystem owners.
- Both implementations now key ownership and mutation locks by the resolved parent directory plus the final entry name. Resolving only the parent preserves final symbolic-link entry semantics while unifying aliases through `.`/`..` and parent-directory symlinks. Filesystem operations still use the requested path.
- The isolated Rust ARM64 regression passed 1/1. The isolated C++ ARM64 `filesystem-scope-alias-replacement` module passed 1/1 with 281/281 assertions; its independent host-linker prerequisite passed 1/1 with 13/13 assertions. Module-specific source snapshots, commands, and results are archived under `rust-filesystem-scope-alias-replacement-arm64-20261124-r1/` and `cpp-filesystem-scope-alias-replacement-arm64-20261124-r1/`.
- Only the C++ module contributes its own GA point. This closes the path-alias replacement case only; it does not establish full filesystem parity or performance.

### C++/Rust SQLite TEXT UTF-8 boundary

- Root cause: SQLite can store arbitrary bytes in a `TEXT` value. Rust decodes
  SQL TEXT into `String` and rejects invalid UTF-8, while the C++ connection
  previously copied those bytes directly into its string alternative.
- C++ now validates SQLite TEXT bytes before constructing `SqliteValue`; an
  invalid value fails with `SQLITE_MISMATCH`. Rust already rejected the same
  value during SQLx string decoding; its isolated regression test confirms the
  behavior and verifies a subsequent valid query still works.
- The isolated ARM64 C++ module `sqlite_query_rejects_invalid_utf8_text` passed
  1/1 with 6/6 assertions, including a successful valid-text query after the
  rejected result. The isolated Rust
  `database_runtime::tests::query_rejects_invalid_utf8_text` test passed 1/1.
- Module-specific commands, source manifests, snapshots, and results are
  recorded under `docs/plan/evidence/runtime-backend-validation/` in the
  corresponding `*-sqlite-text-utf8-arm64-20261124-r1/` directories. The C++
  module contributes one GA point; this closes only the SQLite TEXT decoding
  mismatch and does not establish full database parity or performance.

### C++/Rust SQLite default storage profile

- Root cause: the C++ default `RollbackFull` profile explicitly switches an
  existing file to `journal_mode=DELETE` and verifies `synchronous=FULL`.
  SQLx leaves `journal_mode` unset by default, so Rust preserved a file's
  existing WAL mode even though the corresponding C++ open changed it to
  rollback journaling.
- Rust now explicitly selects `SqliteJournalMode::Delete` and
  `SqliteSynchronous::Full` at the shared pool-open boundary. This applies to
  every connection created by that pool.
- One isolated ARM64 module seeded an existing database as WAL, opened it
  through the Rust runtime, and checked two separate pool connections. Both
  reported `journal_mode=delete` and `synchronous=2` under
  `solution-native-baseline` and `solution-specialized-interpreter`, each in a
  separate process.
- A second independent module opened `sqlite::memory:` under both backends and
  confirmed that SQLite retained `journal_mode=memory` and
  `synchronous=2` (FULL).
- Commands, source snapshots, binary identities, and results are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-default-storage-policy-arm64-20261124-r1/`.
  This aligns the Rust open path with the C++ default profile only; it does not
  claim Rust support for C++'s WAL or PERSIST profiles, full database parity,
  performance, or a V1/GA point.

### C++/Rust SQLite URL filename boundary

- Root cause: both C++ database service owners strip only the `sqlite:` scheme
  and pass the remaining bytes as the filename. Rust used SQLx's URL parser,
  which percent-decodes the path and applies options such as `?mode=ro`; the
  same VJ URL could therefore open a different path or mode across runtimes.
- Rust now validates the scheme and nonempty NUL-free suffix, then passes the
  suffix verbatim to `SqliteConnectOptions::filename`. The in-memory pool
  decision now checks for the exact `:memory:` filename, matching C++.
- An isolated ARM64 module created and wrote a private file whose literal name
  ended in `?mode=ro`. It passed 1/1 under both
  `solution-native-baseline` and `solution-specialized-interpreter`, in
  separate processes.
- Commands and source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-url-filename-contract-arm64-20261124-r1/`.
  The C++ boundary already matched this contract, so no C++ change was needed.
  This closes only the filename-suffix interpretation mismatch; it adds no V1
  cell, GA point, performance result, or full database parity claim.

### C++/Rust SQLite close admission and operation lifetime

- Root causes: Rust pool close did not wait for operations already admitted;
  the host receiver also spawned work before reserving admission, so a later
  close command could win the race before an earlier-received query was polled.
  Transaction commands could not reserve admission by awaiting the transaction
  map, because transaction execution holds that Tokio mutex across SQL awaits
  and would block reception of unrelated commands.
- Rust now gives each database pool a shared lifecycle gate and RAII operation
  leases. The service receiver reserves a pool lease before spawning each
  database operation. Each task retains a completion lease through enqueueing
  its host completion event, so close cannot overtake earlier received work.
  Close removes the capability and marks that owner closing at command
  reception, waits for admitted async-operation and completion leases, rolls
  back remaining transactions, then closes the pool. Transaction begin checks the closing
  state before publishing its capability and rolls back if close has started.
- Transaction operations use a separate, short-held token-to-pool admission
  index. The receiver can reserve without awaiting the global
  transaction execution mutex; transaction SQL and lifecycle remain owned by
  the existing transaction map. Completion, database close, and periodic
  cancellation pruning remove stale index entries.
- Four isolated ARM64 modules passed under both
  `solution-native-baseline` and `solution-specialized-interpreter`, each in
  separate Cargo processes: close waits for an admitted query; close waits for
  a pre-spawn admission and its completion lease; transaction admission does
  not wait for the transaction execution lock; and a begin blocked on the sole
  in-memory connection is rolled back without publishing a capability after
  close begins.
- Evidence and source snapshots are in
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-admitted-query-arm64-20261124-r1/`,
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-admitted-begin-arm64-20261124-r1/`,
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-command-admission-order-arm64-20261124-r1/`,
  and
  `docs/plan/evidence/runtime-backend-validation/sqlite-close-transaction-index-arm64-20261124-r1/`.
  The existing C++ admission/close owner already satisfies this ordering; no
  C++ source change was necessary. This closes the Rust close-vs-in-flight
  operation boundary only; it does not establish complete database parity,
  performance, or a V1/GA point.

### C++/Rust SQLite duplicate-close capability admission

- The C++ component service accepted another `DbClose` for a database after
  the first close had synchronously stopped admission. Its worker intentionally
  permits close jobs on a closing pool, so each repeated call could add another
  close waiter. Rust removes the database token from its pool registry before
  beginning close; a repeated call is rejected as a stale or invalid capability.
- C++ now rejects `DbClose` at the component capability boundary when the
  resource is already closing, using the same stale-capability diagnostic as
  Rust. No Rust production change was needed because `start_close` already
  removes the capability before marking the pool closing.
- The isolated native ARM64 module `duplicate_database_close_is_rejected`
  passed 1/1 test with 38/38 assertions and contributed its own GA module
  point. It verifies that the first close completes and a second close cannot
  publish another Task. Evidence and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/cpp-rust-sqlite-duplicate-close-arm64-20261124-r1/`.
- This closes repeated close admission only; it does not establish complete
  SQLite/backend parity, performance, or full V1/GA acceptance.

### C++/Rust SQLite synchronous-query admission after close

- C++ `ComponentDatabaseService::query_sync` used
  `DatabaseResource::acquire_accepted`, which bypasses the resource-level
  `closing_` check intended for work admitted before close. A synchronous query
  arriving after close admission could therefore acquire another pool
  connection while close waited for existing work. Rust's `query_sync` obtains
  an operation lease through `get_admitted_pool`, which rejects a closing
  database before acquiring a connection.
- C++ now uses ordinary `DatabaseResource::acquire` for the synchronous query,
  enforcing the close gate at the resource owner, and maps an already-closed
  capability to the same stale-capability diagnostic returned by Rust. Rust
  already satisfies the lifecycle contract and required no source change.
- The isolated native ARM64 module
  `synchronous_query_is_rejected_after_close_admission` passed 1/1 with 46/46
  assertions. It holds one connection from a file-backed pool, admits close,
  then verifies that a synchronous read is rejected while another connection
  remains available. Evidence and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/cpp-rust-sqlite-sync-query-close-admission-arm64-20261124-r1/`.
- This closes only synchronous-query admission after close; it does not
  establish complete SQLite/backend parity, performance, or full V1/GA
  acceptance.

### V1 fifty-first verification cell: mutable array append preserves copy snapshots

- Root cause: the Rust Cranelift append helper mutated the array stored in an
  owner-local handle slot. Copying a handle into a second VJ local therefore
  caused both locals to observe the append. The interpreter instead performs
  copy-on-write on the mutated local, and C++ `ValueStore::array_append` creates
  a new array handle and returns it through the updated value.
- Rust now copies the array's immutable backing values, appends the new element,
  allocates a fresh owner-local array handle, and writes that returned handle
  back to the generated local variable. Other aliases retain their prior array
  version. The C++ owner already had this behavior, so no C++ production change
  was needed.
- The isolated same-checked-CFG differential reproduced the mismatch before
  the fix: interpreter returned `12` while Cranelift returned `22`. After the
  fix, both return `12`. Four separate compatibility modules also passed for
  integer arrays across safepoints, string-array append/index, nominal
  struct-array append/index, and transient-array reclamation.
- Commands, source snapshots, and SHA-256 manifests are in
  `docs/plan/evidence/runtime-backend-validation/native-array-append-copy-snapshot-arm64-20261124-r1/`.
  This closes the copied-local append snapshot case only; it does not establish
  all mutable-array semantics, complete backend parity, performance, or full
  V1/GA acceptance.

### V1 fifty-second verification cell: public HTTP router callback with the production route index

- Root cause in the earlier callback fixture: its test host returned a source
  RouteIndex containing only routeCount and hard-coded GET /selected as the
  match result. The fixture therefore bypassed the production route trie and
  could not prove dynamic path matching.
- The isolated host now builds and owns the same HttpRouteIndex used by the
  production host, validates its task owner, and calls its matcher. The single
  callback request uses /users/4%32; the real std.httpRouter path extracts the
  dynamic parameter and the production URL decoder returns "42".
  Interpreter and Cranelift execute the same checked CFG and both return 1;
  the callback response is checked for status 13 and body "42", and the test
  verifies callback release and server-task completion.
- Validation: the ARM64 module passed 1/1 in its own Cargo test process;
  formatting and scoped diff checks passed. Source snapshots, command, result,
  and SHA-256 manifest are in
  docs/plan/evidence/runtime-backend-validation/actual-http-router-callback-route-index-arm64-20261124-r1/.
- This exercises the production standard-library compileRoutes,
  serveWithMiddleware, and dispatch bodies plus production route-index
  matching and path decoding. The test host still supplies the serveHttp
  request/event boundary; it opens no listener or socket. It is not full
  network-service parity, a performance result, or full V1/GA acceptance.
- After the aggregate handler-target propagation change, the same isolated
  callback differential was rerun on native ARM64 with the exact-filtered
  `driver::tests::native_backend_runs_public_http_router_callback_path`
  selector and passed 1/1. Current source snapshots and the retest result are
  archived separately in
  `docs/plan/evidence/runtime-backend-validation/actual-http-router-callback-route-index-arm64-20261124-r2/`.

### V1 fifty-third verification cell: one real HTTP callback reaches the dynamic route handler

- A focused CLI module starts an ordinary VJ HTTP server on a leased loopback
  port and sends exactly one request to `/users/4%32`. The production
  `std.httpRouter` compiler, route index, dispatcher, HTTP listener, callback
  bridge, and path decoder participate. The response is checked for status
  200 and body `id=42 path=/users/4%32`.
- The module passed 1/1 under both `solution-native-baseline` and
  `solution-specialized-interpreter`, each in an exact-filtered Cargo process
  with its own temporary package/cache and target-specific build directory.
- The first native run exposed a stale three-field `Response` initializer in
  the existing CLI fixture after the HTTP ABI added `filePath` and
  `removeFileAfterOpen`. The fixture now supplies the empty-file defaults;
  both backend runs then passed.
- Commands, raw stdout/stderr, and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/native-http-single-callback-arm64-20261124-r1/`.
- This proves one loopback request/response through the native-baseline and
  interpreter configurations. It does not establish performance, concurrent
  HTTP behavior, external deployment, full backend parity, or full V1/GA
  acceptance.

### V1 fifty-fourth verification cell: Rust route index matches the C++ linear contract

- The C++ route index module passed its linear-reference test through the
  guarded ARM64 Zig target. It completed 106,400 doctest assertions, including
  106,398 route lookups over the finite pattern/path/method matrix and
  deterministic generated route sets.
- Rust now has a single isolated unit module using an independent linear
  matcher. It passed 1/1 and 106,398 reference lookups over the same finite
  matrix, plus deterministic generated route sets and empty, owned-index,
  method-case, and deep-path cases.
- No routing mismatch was found, so neither production matcher needed a
  behavior change. Source snapshots, command output, and SHA-256 manifest are
  archived in
  `docs/plan/evidence/runtime-backend-validation/http-route-index-cpp-rust-reference-parity-arm64-20261124-r1/`.
- This verifies route-selection semantics at the C++ and Rust index owners; it
  does not claim end-to-end C++/Rust service parity, performance, or full
  V1/GA acceptance.

### V1 fifty-fifth verification cell: C++ and Rust URL path-segment decoding

- The C++ URL decoder contract now has one production helper,
  `url_detail::decode_path_segment`, shared by the regular URL host, inline
  host, and compiled host. This removes three separate compositions of percent
  decoding and UTF-8 validation that could drift independently.
- The isolated C++ doctest and filtered Rust unit test both pass on native
  ARM64. They cover literal `+`, one-pass percent decoding, valid UTF-8,
  malformed escapes, truncated encodings, overlong encodings, surrogates, and
  code points above U+10FFFF. C++ passed 15/15 assertions; Rust passed 1/1
  test.
- No C++/Rust contract mismatch was observed. The pure C++ helper extraction
  centralizes existing behavior; Rust production behavior did not need a
  change. Source snapshots, exact commands, outputs, and SHA-256 manifest are
  archived in
  `docs/plan/evidence/runtime-backend-validation/url-path-segment-cpp-rust-contract-arm64-20261124-r1/`.
- This verifies the shared decoder contract and unit-level parity. It does not
  claim complete C++/Rust HTTP service parity, performance, or full V1/GA
  acceptance.

### V1 fifty-sixth verification cell: duplicate JSON object members retain order

- The Rust JSON visitor previously indexed object members by key and replaced
  an earlier value when the input repeated a key. The C++ JSON host and VJ's
  sequence-shaped `JsonValue.Object([JsonField])` preserve every member in
  input order. Rust now appends each visited member, matching that contract.
- The atomic C++ doctest round-trips
  `{"dup":1,"middle":0,"dup":2}` byte-for-byte and passed 1/1 test with
  8/8 assertions. The isolated Rust regression checks all three ordered
  members and the same serialized output; it passed 1/1 test. Both ran on
  native ARM64 in separate processes.
- Exact commands, source snapshots, results, and SHA-256 manifest are archived
  in
  `docs/plan/evidence/runtime-backend-validation/json-duplicate-key-order-cpp-rust-arm64-20261124-r1/`.
- This verifies only duplicate-member preservation and ordering across these
  parse/stringify paths. It does not establish broad JSON parity, service
  parity, performance, or full V1/GA acceptance.

### V1 fifty-seventh verification cell: JSON numeric representation parity

- The C++ `JsonValueHost` and `ComponentJson` encoders used `snprintf("%.17g")`,
  while Rust's JSON serializer emitted the shortest round-trip representation.
  That made equivalent Float values produce different JSON bytes and encoded
  negative zero as `-0`, which reparses as an Integer. Both C++ owners now use
  one shared shortest-round-trip formatter that appends `.0` when needed to
  retain the Float representation.
- C++ already converts positive unsigned integer tokens above `i64::MAX` to
  Float. Rust previously rejected those values; its JSON visitor now uses the
  same Integer/Float boundary. The literal `9223372036854775808` serializes as
  `9.223372036854776e+18`, and negative zero remains `-0.0`.
- Independent ARM64 C++ modules passed: the focused JsonValueHost numeric
  contract (78/78 assertions) and a dedicated ComponentJson Float-text module
  (75/75). The isolated Rust module passed 1/1. The corpus covers exponent
  notation thresholds, multi-digit mantissas, positive and negative values,
  over-range unsigned integers, and negative zero. Both C++ owners emit the
  Rust spellings; ComponentJson's focused check runs separately from its
  broader ownership and allocation tests.
- Exact commands, source snapshots, outputs, and SHA-256 manifest are archived
  in
  `docs/plan/evidence/runtime-backend-validation/json-integer-range-cpp-rust-arm64-20261124-r1/`.
- The boundary checks exposed two `to_chars` formatting differences: negative
  exponent zero-padding (`1e-06` versus Rust's `1e-6`) and notation selection
  (`1e-5`/`1e+15` versus Rust's `0.00001`/`1000000000000000.0`). The shared C++
  formatter now expands scientific notation to decimal in the tested exponent
  interval -5 through 15, and removes leading zeroes from exponents outside
  that interval. A second test caught exponent handling being skipped for a
  mantissa containing a decimal point; the formatter now records that point
  and continues through exponent conversion. The three implementations pass
  the same tested numeric corpus. This closes only the tested integer-boundary
  and Float-text mismatches; it does not establish complete JSON parity,
  service parity, performance, or full V1/GA acceptance.

- A supplemental native ARM64 differential compared the production C++ float
  formatter with the locked Rust `serde_json` serializer for 15,000 finite
  `f64` bit patterns, including exponent thresholds, subnormal/normal edges,
  varied powers-of-ten mantissas, and a deterministic random corpus. All 15,000
  serialized number texts matched byte-for-byte. Input, exact helper snapshots,
  separate process outputs, runner, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/json-float-format-random-differential-arm64-20261124-r1/`.
  This adds no V1/GA cell and does not prove complete JSON parity.

### V1 fifty-eighth verification cell: invalid JSON fails consistently

- The Rust `std.json.parse` contract reports malformed input as a runtime
  error, but both C++ typed JSON owners converted parser failure into
  `JsonValue::Null`. `JsonValueHost::parse`, `ComponentJson::parse`, and the
  bounded ComponentJson host path now return failure before publishing any
  value. `std.json.parseValue` documents the same invalid-input behavior;
  Rust's parser already followed it.
- Independent C++ modules passed for `JsonValueHost` and both ComponentJson
  parse entry points. Each rejects `{` with `invalid JSON`; the JsonValueHost
  sentinel remains unchanged, and a failed ComponentJson construction can
  subsequently parse `null`. The broader owner modules also passed with
  malformed inputs checking `isValid == false` and parse failure.
- The isolated Rust parser test passed 1/1. C++ owner modules passed 9/9 and
  11/11 focused assertions; broader JsonValueHost and ComponentJson modules
  passed 465/465 and 656/656 assertions respectively. Each module ran in its
  own process on native ARM64.
- Exact commands, source snapshots, and SHA-256 manifest are archived in
  `docs/plan/evidence/runtime-backend-validation/json-parse-error-cpp-rust-arm64-20261124-r1/`.
- This verifies the selected malformed-input/error-publication boundary only;
  it does not establish full JSON parity, service parity, performance, or full
  V1/GA acceptance.

### V1 fifty-ninth verification cell: JSON string encoding uses one C++ owner

- `JsonValueHost` and `ComponentJson` had separate JSON string escaping loops;
  only `JsonValueHost` validated UTF-8 before serialization. The duplicate
  implementation could drift, and ComponentJson depended on the String
  construction boundary to guarantee valid UTF-8. Both encoders now use the
  shared `json_string.hpp` validator and appender while retaining their
  owner-specific error messages. ComponentHeap continues to reject invalid
  UTF-8 at String construction.
- Two isolated native ARM64 C++ modules passed independently: JsonValueHost
  (34/34 assertions, including rejection without publishing an invalid
  string) and ComponentJson (32/32 assertions, including rejection at the
  ComponentHeap String boundary). The isolated Rust string contract passed
  1/1 test. The fixed corpus covers controls, quotes, backslashes, UTF-8,
  U+2028/U+2029, and HTML-sensitive characters.
- Commands, source snapshots, results, and SHA-256 manifest are archived in
  `docs/plan/evidence/runtime-backend-validation/json-string-encoding-cpp-rust-arm64-20261124-r1/`.
- This verifies the selected escaping and UTF-8 boundaries only; it does not
  establish complete JSON/backend parity, service parity, performance, or
  full V1/GA acceptance.

### V1 sixtieth verification cell: UTC date-time host contract

- C++ ordinary-host and component-host UTC formatting had separate
  implementations. The component path rejected an empty format, accepted an
  embedded-NUL format by truncating it, and narrowed timestamps without the
  ordinary host's `time_t` range check. Both C++ paths now use one formatter.
  Rust's parse and format helpers explicitly reject embedded NUL, matching the
  C++ string boundary. Chrono also required complete date/time fields while
  C++ `std::get_time` starts from the Unix epoch fields; Rust now fills only
  absent fields with those same defaults and rejects the date directives that
  C++ explicitly refuses to interpret. Chrono also accepts leap-second value
  60 and normalizes it into the next timestamp, while the C++ host rejects
  every second above 59. Rust now checks the parsed second before Chrono's
  conversion so it preserves the C++ boundary. Chrono also recognizes its
  fractional-second and extended timezone directives (`%f`, `%.f`, `%:z`, and
  `%+`), which `std::get_time` rejects. Fractional seconds cannot be preserved
  by the integer-seconds return type, and Chrono's naive conversion does not
  reconcile parsed offsets; the Rust directive scan now rejects these
  extensions, including width and colon modifiers, before conversion.
- Independent native ARM64 modules passed: the C++ ordinary date-time host
  (240/240 assertions in the latest run), the isolated component host-handoff
  module (21/21 assertions; 196 unrelated cases skipped), and the Rust datetime
  contract (1/1 Cargo test before the latest formatter additions). The
  component module compiled the production executor after its formatter was
  routed through the shared helper; that selected case does not execute the
  datetime host branch. C++ and Rust both cover empty format,
  epoch formatting/parsing, year-only and date-only input, invalid dates,
  rejected timezone/week/year-day directives, and embedded NUL. Both reject
  hour 24, minute 60, second 60, `%f` fractional seconds, `%:z` offsets, and `%+`
  RFC3339 input; Rust also checks the `%.f` fraction form. C++ additionally
  checks timestamp overflow.
- Commands, source snapshots, results, and SHA-256 manifest are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-contract-cpp-rust-arm64-20261124-r1/`.
- The leap-second normalization repro, Rust repair, and updated Rust test are
  archived separately in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-second-range-cpp-rust-arm64-20261124-r2/`.
- Chrono-only fractional/offset directive boundaries and their Rust rejection
  are archived separately in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-format-extension-cpp-rust-arm64-20261124-r3/`.
- Date-time formatting also had a cross-platform dialect mismatch. macOS
  `strftime` emitted `%f` as `f`, `%.3f` as `.3f`, `%:z` as `:z`, and `%z` as
  `+0800` for a `gmtime_r` calendar; Linux glibc emitted `%z` as `+0000` but
  `%Z` as `GMT`, while Chrono uses UTC and emits `%Z` as `UTC`. C++ now expands
  UTC timezone directives to canonical `+0000`, `+00:00`, `+00:00:00`, `+00`,
  and `UTC` before calling `strftime`; Rust retains the equivalent Chrono UTC
  directives. Both implementations reject fractional seconds, RFC3339 `%+`,
  unsupported timezone modifiers, and incomplete directives before formatting.
  Isolated ARM64 modules pass: C++ 214/214 assertions and Rust 1/1 test. A
  Docker x86_64 correctness run both reproduces the glibc `%z`/`%Z` mismatch
  and compiles/calls the production C++ formatter, which returns the canonical
  UTC spellings; it is not performance evidence.
  The exact probe output, source snapshots, test results, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-format-output-cpp-rust-arm64-20261124-r4/`.
- A native macOS dialect probe found two directives that differed despite the
  same UTC epoch input: libc `strftime` returned local-time-derived `-27000` for
  `%s` and literal `P` for `%P`, while Chrono returned Unix second `0` and `am`.
  The C++ host now expands `%s` from the input timestamp and `%P` from its UTC
  hour before calling libc; the Rust host retains Chrono's matching semantics.
  Both reject modifiers on these directives. The updated isolated C++ module
  passed 240/240 assertions. A fresh rustc harness compiled the exact current
  Rust host helper bodies against the locked Chrono artifact and passed seven
  formatter assertions; the full Cargo unit target was not rebuilt because
  Cargo target-cache usage exceeds the plan budget. Probe source and output,
  production source snapshots, test results, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-format-libc-directives-cpp-rust-arm64-20261124-r5/`.
- A focused C++/Rust contract review found one remaining parse mismatch: C++
  rejects an empty input or empty format, while Rust Chrono treats an empty
  format as an epoch parse. Rust now rejects both cases at the host boundary.
  The same isolated module also verifies the shared `%E`/`%O` normalization and
  unsupported-directive rejection contract. Native ARM64 C++ passed 291/291
  assertions; a separate `rustc` harness compiled the exact production Rust
  helpers against the existing locked Chrono artifact and passed 11/11
  assertions. This is not a full Cargo unit run. The refreshed source snapshots,
  exact helper harness runner, commands, results, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-directive-contract-cpp-rust-arm64-20261124-r6/`.
- A final C++/Rust review found that C++ rejected plain `%z` while checking
  only the first character after `%`; colon-modified timezone forms could reach
  implementation-specific `std::get_time` parsing. C++ now scans past validated
  modifiers before rejecting timezone fields, matching Rust's existing rule.
  The new isolated preflight case passed 7/7 assertions and the existing host
  contract case passed 291/291 on native ARM64. The guarded build-graph help
  query loaded the test configuration without executing other cases. Source
  snapshots, commands, results, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-host-parse-modifier-preflight-cpp-rust-arm64-20261124-r7/`.
- This closes only the tested date-time host boundary; it does not establish
  complete date-time format-language parity, service/backend parity,
  performance, or full V1/GA acceptance.

### V1 sixty-first verification cell: native VJBlog public feed JSON contract

- The ordinary interpreter test already exercises the production public feed
  route against a fixed Node-equivalent feed and metadata JSON contract. The
  native backend previously checked only metadata and nullable SQL rows. A new
  atomic Cranelift module reuses the same isolated database schema, rows,
  requests, and expected JSON bytes as the interpreter feed test.
- The native ARM64 integration module passed 1/1 with 78 unrelated cases
  filtered. The existing interpreter test binary passed its matching exact
  test 1/1 with 67 unrelated cases filtered. Each selected test ran in a
  separate process with its own temporary package, SQLite file, cache path,
  workspace source, and loopback port.
- The exact commands, test source snapshot, route source snapshot, producer
  identities, output, and hashes are archived in
  `docs/plan/evidence/runtime-backend-validation/native-vjblog-feed-json-arm64-20261124-r1/`.
- This verifies one public feed/metadata workload and adds one V1 verification
  cell. It does not establish all VJBlog routes, C++ product parity, performance,
  or full V1 completion.

### Build cache budget status

- The plan's initial 4 GiB combined Cargo target-cache budget is exceeded. After
  the native feed acquisition, the stable Cranelift target directory measured
  4,383,460 KiB and the interpreter directory 2,063,636 KiB. The Cranelift
  directory was about 3.8 GiB before the acquisition. The caches remain intact
  for reuse; further Cargo builds require safe cache retirement or an explicit
  budget revision. This does not block source review or other non-build work.

### Test isolation correction: Rust filesystem temporary roots

- The `filesystem_runtime` tests previously generated the same
  `vj-remove-file-<pid>` directory in two independent tests. When Cargo ran
  those tests concurrently in its unit-test process, both could create or
  mutate the same path.
- The test-only root allocator now combines the process ID with an atomic
  sequence and retries an existing name. Eight concurrent allocations passed
  with eight unique paths. The remove-file, create-directory, and write-bytes
  fixture tests each also passed in separate exact-filtered processes.
- Commands, outputs, and the source snapshot are archived in
  `docs/plan/evidence/runtime-backend-validation/rust-test-root-isolation-arm64-20261124-r1/`.
  This fixes test-fixture isolation only; it adds no V1 acceptance, GA point,
  production behavior claim, or performance result.

### C++ HTTP coordinator allocation-failure cleanup

- `ComponentHttpJobCoordinator::fail` is `noexcept`, but previously recorded
  the first failure through allocating `std::string::assign` and allocating log
  sanitization. An allocation failure while handling an HTTP submission
  failure could therefore escape the `noexcept` boundary and terminate the
  process before request and loop resources were released.
- The C++ coordinator now stores its bounded failure reason in a fixed buffer,
  sanitizes the log field on the stack, and isolates cleanup operations so an
  exception in one cancellation/close step does not skip later cleanup. The
  atomic native ARM64 regression module injected an allocation failure from
  the request-admitted hook and passed 1/1 selected module with 9/9 assertions
  (197 unrelated module cases skipped).
- Evidence, exact source snapshots, command, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/cpp-http-coordinator-noexcept-cleanup-arm64-20261124-r1/`.
- This is a C++ owning-boundary repair, not a Rust Cranelift semantic gap:
  Rust's HTTP submission path returns a `Result` and releases the callback and
  task on failure rather than executing this C++ `noexcept` coordinator path.
  No Rust change is warranted. This scoped regression does not close V1, prove
  C++/Rust backend parity, establish service parity, or make a performance
  claim.

### C++ database close-admission boundary

- The component database owner rejects a second close after close admission
  has begun and rejects a new synchronous query against a closing capability.
  Rust enforces the same admission boundary through `DatabasePool::admit`:
  close removes the capability and marks it closing, while already admitted
  operations retain a lease that close waits to drain.
- The isolated native ARM64 C++ module
  `synchronous_query_is_rejected_after_close_admission` passed 46/46
  assertions. It holds a pool lease, starts close, verifies that a new
  synchronous query is rejected before effects, releases the lease, and
  completes close. Exact source snapshots, command, result, and hashes are in
  `docs/plan/evidence/runtime-backend-validation/cpp-database-close-admission-arm64-20261124-r1/`.
- The separate isolated native ARM64 module
  `duplicate_database_close_is_rejected` passed 38/38 assertions and proves a
  second close cannot be submitted while the first close owns admission. Its
  independent process evidence is in
  `docs/plan/evidence/runtime-backend-validation/cpp-database-duplicate-close-arm64-20261124-r1/`.
- This validates the C++ close/admission boundary against the Rust lifecycle
  contract; it does not add a Rust backend test cell or establish complete
  C++/Rust database parity, V1 completion, or performance.


### C++/Rust UTC calendar-year boundary

- Root cause: the documented date-time contract bounds calendar years to
  `std::chrono::year` (-32767 through 32767), but C++ delegated `%Y` parsing to
  `std::get_time`, which did not accept the signed extended-year syntax that
  Chrono accepts. C library formatting also differed from Chrono for canonical
  signed extended years.
- C++ now parses a single `%Y` field explicitly, delegates its surrounding
  fields to `std::get_time`, emits Chrono-compatible signed extended-year
  output, and rejects years outside the shared range. Rust applies the same
  range to parse and format results.
- The isolated native ARM64 C++ module passed 324/324 assertions. A `rustc`
  harness compiled the exact production Rust helper functions against the locked
  Chrono artifact and passed 11/11 assertions. The full Cargo test target was
  not rebuilt because its existing target cache exceeds the plan budget.
- Evidence and source snapshots are archived in
  `docs/plan/evidence/runtime-backend-validation/datetime-year-bound-cpp-rust-arm64-20261124-r1/`.
  This closes only the tested calendar-year boundary; it adds no V1/GA point
  and makes no complete datetime-parity or performance claim.


### C++/Rust UTC Int64 timestamp error contract

- A production-helper probe found two reachable mismatches. `Int64::MIN` and
  `Int64::MAX` returned `UTC timestamp conversion failed` from C++ libc but
  `UTC timestamp is outside the supported calendar range` from Rust Chrono.
  With an out-of-range timestamp and invalid format, C++ reported the timestamp
  error first while Rust reported the unsupported-format error first.
- C++ now validates the format before converting the timestamp and checks the
  supported calendar interval before libc. The Rust host already had the desired
  behavior; explicit endpoint and error-precedence assertions now pin it in both
  implementations.
- The isolated native ARM64 C++ module passed 333/333 assertions; the exact
  Rust production-helper harness passed 14/14. The full Cargo target was not
  rebuilt because existing target-cache usage exceeds the plan budget.
- Exact source snapshots and results are in
  `docs/plan/evidence/runtime-backend-validation/datetime-int64-range-error-cpp-rust-arm64-20261124-r1/`.
  This closes only the tested timestamp error contract, not full V1, GA, service
  parity, or performance.


### C++/Rust HTTP response validation and file side effects

- Root cause: Rust `build_response` opened and optionally removed a file-backed
  response before validating its status and headers. The C++ transport validates
  the final status and response framing before opening or removing the file, so
  an invalid Rust response could fail after an externally visible file deletion.
- Rust now validates status and all headers before file access, reserves
  `Content-Length` and `Transfer-Encoding` for the transport, and retains the
  C++ exception for one valid `Content-Length` on an empty-body HEAD response.
- Both transports now keep response-header validation in a pure owner module
  that runs before file access. Rust normalizes malformed names, values, and
  caller-owned framing fields to `InvalidInput` instead of leaking the lower-
  level `http` parser's generic error kind. C++ preserves the rejected field
  index for the existing diagnostic and returns its accepted HEAD length from
  the same validator.
- Added isolated regressions for rejected framing headers preserving the file
  and for the 404 status/header/body fallback, plus a focused framing-contract
  test. `rustfmt --check` and `git diff --check` passed. The enclosing Cargo
  runtime regressions were not run because the existing target cache is 18 GiB,
  above the plan's declared storage budget.
- The extracted production validator's isolated Rust module passed 3/3 tests
  when compiled directly with `rustc --test` against the existing locked `http`
  artifact. This validates the header contract itself, not the enclosing Cargo
  integration or file-removal path.
- The C++ owner module's three atomic doctest cases passed in separate native
  ARM64 processes with 17/17 assertions. The checked-in Zig test target
  registration is present. The guarded ARM64 target
  `test-doctest-http-response-headers` completed successfully and compiled the
  production `http_transport.cpp` call site; its matching target cache grew
  from 0.00 GiB to 1.41 GiB, below the 6 GiB hard limit.
- Exact commands, outputs, frozen source inputs, and SHA-256 manifest are
  archived in
  `docs/plan/evidence/runtime-backend-validation/http-response-headers-cpp-rust-arm64-20261124-r1/`.
- This fixes the Rust response boundary to match C++ ordering and framing
  ownership; it does not establish full HTTP parity, V1 completion, GA
  completion, or performance.


### C++/Rust HTTP text decoding

- Root cause: C++ decodes request text bodies and multipart text fields with
  UTF-8 replacement semantics while retaining their original bytes separately.
  Rust silently converted an invalid ordinary body to the empty string and
  rejected invalid multipart text, so equivalent requests exposed different
  VJ values and multipart outcomes.
- Rust now strips only the UTF-8 BOM at the start of the complete field, then
  calls the locked `encoding_rs 0.8.42` UTF-8 replacement decoder without
  cross-encoding BOM sniffing. `encoding_rs` was already a locked transitive dependency of
  `multer`; it is now declared directly and shared by ordinary request bodies
  and multipart text fields. Raw `bodyBytes` and multipart `bytes` remain
  unchanged. C++ now uses ICU's safe `U8_NEXT_OR_FFFD` replacement macro instead
  of its handwritten validator/decoder. The isolated helper harness links no
  ICU dynamic library; Linux CI and release build environments install
  `libicu-dev` for the headers. The full product link has not been rerun.
- The exact Rust production decoder wrapper passed its isolated ARM64 test 1/1.
  Node `TextDecoder` generated expected bytes for 71,698 malformed, boundary,
  and BOM inputs; the C++ ICU decoder and Rust `encoding_rs` decoder each matched
  that independent table byte-for-byte. The actual multipart parser test passed 1/1
  in a separate process using existing compiled dependency artifacts. No Cargo
  build was run because the existing target cache exceeds the plan's storage
  budget.
- `rustfmt --check` and `git diff --check` passed. Both implementations now
  use established Unicode libraries rather than sharing or porting the previous
  C++ state machine. HTTP transport integration remains unverified; this does
  not establish complete HTTP parity or V1 completion.
- Evidence is in
  `docs/plan/evidence/runtime-backend-validation/http-text-encoding-rs-arm64-20261124-r1/`.

### C++/Rust HTTP request-body and header contract

- The accepted HTTP design says multipart handlers consume `multipartParts` and
  exact `bodyBytes`; `Request.body` is the text convenience view and is empty
  for multipart entities. Rust already followed this rule. C++ incorrectly
  decoded a second full copy of each binary multipart entity into `body`; its
  request decoder now leaves that field empty while retaining all raw bytes and
  decoded typed parts.
- C++ rejects duplicate request `Content-Type` fields before parsing multipart.
  Rust previously selected one `HeaderMap` value and could parse an ambiguous
  request. Rust now counts the complete field set, publishes the same duplicate
  error, and does not publish partial multipart fields. Media-type detection
  now compares the exact essence before parameters, so `multipart/form-datax`
  is not mistaken for `multipart/form-data`.
- C++ maps HTTP field octets to Latin-1 scalars so every allowed octet remains
  distinguishable in VJ Strings. Rust previously used `HeaderValue::to_str`,
  which rejected allowed `obs-text` and could turn a request into a transport
  error. Rust now maps request header values and multipart part Content-Type
  metadata through the same octet-preserving conversion. RFC 9110 §5.5 says
  recipients should treat `obs-text` as opaque; the one-to-one Latin-1 scalar
  mapping preserves that information.
- Independent ARM64 modules passed: C++ decoded-request contract 1/1 test and
  14/14 assertions; Rust request-header selector 2/2 tests; Rust HTTP text and
  metadata decoder 3/3 tests; Rust multipart parser 14/14 tests. C++ used
  `./scripts/maintenance/vj_build.sh test-doctest-http-decoded-request` with
  the stable target cache. Rust modules used direct `rustc --test` builds
  against pre-existing locked `http`, `encoding_rs`, `bytes`, `futures_util`,
  `mime`, `multer`, and `tokio` artifacts; no Cargo target rebuild was run.
  `rustfmt --check` and `git diff --check` passed. Detailed producer identities,
  frozen inputs, and receipts are in
  [HTTP request contract evidence](evidence/runtime-backend-validation/http-request-contract-arm64-20261124-r1/).
- This closes only these request conversion boundaries. It does not establish
  live HTTP transport integration, full C++/Rust HTTP parity, V1 completion,
  GA completion, or performance.

### C++/Rust multipart resource limits

- The Rust parser's reachable request contract bounds 512 parts, 256 files,
  256 text fields, and each field/file payload at 10 MiB. C++ previously
  bounded only the overall transport body, 1,000 parts, and per-part header
  bytes. Thus the same body could be accepted by C++ and rejected by Rust;
  limiting only total bytes also left C++ with a much larger per-request object
  count.
- Rust's `multer` parser also caps each part at 32 headers; C++ had no header
  count bound, and its 64 KiB header-byte bound was missing in Rust. Both are
  now explicit parser limits.
- C++ now uses the Rust contract defaults, checks per-part and header-byte
  bounds while framing views, and applies separate file/text-field/header
  counters while decoding. Rust's 10 MiB per-part limit now lives at the
  multipart parser owner and is passed from the HTTP listener there. Limits
  reject the complete multipart result before publishing partial parts.
- The isolated C++ ARM64 module passed 1/1 test and 13/13 assertions. It checks
  contract defaults and independent part, file, field, header-count,
  header-byte, and payload-size limits. The isolated Rust ARM64 parser module
  passed 16/16 tests; it accepts exactly 512 parts, 256 files, 256 fields, 32
  headers, and 64 KiB of part-header bytes, and rejects over-limit inputs.
  `rustfmt --check` and `git diff --check` passed. Evidence and frozen source
  inputs are in
  [multipart limit contract evidence](evidence/runtime-backend-validation/http-multipart-limits-arm64-20261124-r1/).
- This closes these parser resource bounds only. It does not establish live
  transport integration, full request-body parity, V1 completion, GA
  completion, or performance.

### C++/Rust HTTP request-body hard limit

- Rust accepted `maxRequestBodyBytes` only in `1..=67,108,864`; C++ accepted
  zero and larger values through its host configuration and passed them to the
  transport. This was a reachable acceptance and memory-boundary divergence.
- The request-limit contract now has a small owner module per backend. C++
  validates at the live `ComponentHttpValues::read_config` boundary and again
  at the transport listener; Rust uses the same range at configuration
  decoding and applies the hard cap at body accumulation. Both report the same
  configuration-range error.
- The isolated C++ ARM64 module passed 1/1 test and 6/6 assertions. The
  isolated Rust ARM64 module passed 2/2 tests. The guarded ARM64 product build
  also completed successfully, compiling the changed C++ transport path.
  Evidence and frozen inputs are in
  [request body limit evidence](evidence/runtime-backend-validation/http-request-body-limit-arm64-20261124-r1/).
- This closes only the configured request-body limit boundary. It does not
  establish live HTTP listener integration, full C++/Rust HTTP parity, V1
  completion, GA completion, or performance.

### C++/Rust HTTP/1 request framing admission

- The request callback is the last shared application boundary before either
  implementation reads the body or dispatches a VJ route. uWebSockets invokes
  it after parsing headers but before applying its body-length parser. Its
  header lookup returns the first matching value, so relying on that lookup
  alone could let an ambiguous duplicate `Content-Length` determine the body
  boundary.
- Both backends now inspect the complete parsed header set before body
  accumulation or route effects. They require exactly one non-empty `Host`,
  accept at most one decimal `Content-Length`, accept only the single
  `chunked` transfer coding supported by both transports, and reject
  `Content-Length` combined with `Transfer-Encoding`. Rejections return 400
  with connection close. Rejecting duplicate or comma-form lengths is an
  explicit shared parser-subset policy; it prevents the C++ first-value parser
  and Rust `HeaderMap` from assigning different body boundaries.
- The isolated C++ module passed 2/2 test cases and 12/12 assertions. The
  isolated Rust helper module passed 2/2 tests. A guarded native ARM64 product
  build compiled the C++ transport admission call. After the final policy
  tightening, the exact C++ helper and its two atomic cases were rebuilt and
  passed directly; the Rust production helper source passed direct `rustc
  --test` against the existing `http` artifact. No Cargo target rebuild was
  run because its existing cache is above the active storage budget.
- RFC 9112 requires one Host field, permits rejecting CL/TE ambiguity only
  when the connection is closed, and identifies the ambiguity as a
  request-smuggling risk. The gate checks Host presence, uniqueness, and
  emptiness, but does not yet parse the full URI-authority grammar. This module
  does not claim full HTTP/1 parser conformance or live socket-level rejection
  evidence.
- This closes the isolated framing-admission boundary only. It does not
  establish Rust runtime integration by a Cargo build, live HTTP transport
  behavior, full C++/Rust HTTP parity, V1 completion, GA completion, or
  performance.
