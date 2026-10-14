# C++ Callable ABI Investigation

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Status

Source-backed investigation and proposed direction. No callable ABI replacement is implemented or measured. Rust remains unchanged.

## Confirmed mismatch

The shared typed-slot executor resolves three callable categories: tagged program-function identities, generation-checked closure identities, and host identities containing module/ordinal data. Indirect host calls require a checked result-type identity. The scheduler validates owners and argument/result types before dispatch.

The native program compiler's indirect calls instead use a finite set of program targets inferred from FunctionId, PHIs, locals, arguments and returns. It emits a switch over those program IDs. This does not implement arbitrary host identities or live closure environments. Its copied program view also rejects global and initializer tables. Accordingly, the strategy eligibility guard rejects all indirect calls, closures and global access rather than exposing the narrower native implementation as general support. Removing that guard would violate the product callable contract.

These facts explain the capability boundary, not its total CPU cost. The traced `text` and `safeRequestId` rejections are evidence of real workload impact; their precise callee identities and time contribution still require diagnostic attribution.

## Proposed shared execution contract

Use one owner for runtime callable resolution and checked invocation across interpreted and compiled execution. Compiled call sites pass the callable identity, checked signature/result identity and arguments through a versioned runtime context. The owner validates arena, generation, target, capture environment and ABI, then selects the installed native entry or interpreter entry for the resolved function. Host entries retain checked module/ordinal/result validation. Async entries create scheduler-owned tasks; they cannot use a synchronous scalar return ABI.

A compiled frame must expose managed live values to the same root owner before allocation, host dispatch or nested calls. Roots remain published until the call settles; failure paths release frame ownership exactly once. Capture slots and globals are accessed through the program-instance owner. No raw function index may masquerade as a host or closure identity.

The first implementation should establish synchronous checked invocation and shared root/frame ownership. Resumable async entries then use existing typed-CFG suspension state and liveness spills, with explicit completion/suspension/failure results. Native availability changes only entry selection, never semantics. Delete superseded target-only invocation paths once equivalent behavior and measurement gates pass.

## Mature mechanism and tradeoff

V8 Sparkplug mirrors interpreter frame conventions so stack walking, runtime operations and transitions share established state. This supports the architectural choice of shared frame/runtime ownership rather than a separate scalar execution universe. It does not justify copying V8's dynamic semantics or specific stack layout. Shared slots can increase memory traffic; benchmark total application CPU and latency against reduced decoding and translation costs. [Official Sparkplug design](https://v8.dev/blog/sparkplug).

## Required evidence before implementation

Map actual rejected indirect calls to host, program and closure categories; quantify their current request cost. Specify the context ABI, root publication, recursion, capture lifetime and failure invariants. Regression gates include foreign/stale callables, host/program collisions, checked result rejection, nested GC, closure reclamation and failures. Async gates additionally include resume, cancellation and teardown. Benchmark the ordinary application with all five flags and report compilation coverage separately from CPU attribution.

## Additional frontend ownership finding

The source checker sets `selected_target` only in the identifier-call branch (`type_checker.cpp`, around lines 5883–5937). Its final checked-call publication copies that pointer. Namespace member expressions can have a checked function binding, and `checked_expression_cfg.hpp::function_value` can recognize its compiler host contract, but their calls reach the indirect-call branch when `checked_target` remains null.

Real affected source includes `safeRequestId` calls to `strings.len`, `strings.indexOf` and `strings.substring`, and route-local `text` calls to `strings.fromInt` and `json.stringifyValue`. This is static source evidence of a lost declaration identity; exact per-site dynamic counts remain unmeasured. It is distinct from first-class dynamically selected functions.

Before extending the native dynamic ABI, repair declaration identity at the semantic owner: publish a target for a proven immutable namespace function member after member resolution and complete argument/overload checking. Do not infer it from a spelling in the backend, promote mutable object fields, omit receiver arguments, or skip overload/generic specialization. Existing direct host-call lowering can then consume that authoritative identity. Genuine dynamic callables still require the shared runtime contract above.

Acceptance must distinguish immutable namespace calls from mutable function fields and methods with receivers, and verify overload choice, rejected arguments and indirect host identity collisions. Re-trace actual CFG eligibility and repeat five-strategy ordinary workloads before claiming performance progress.

## Implemented namespace declaration publication

The C++ semantic checker now feeds resolved module-member function declarations into the same overload selection used by identifier calls. It updates the matching AST binding field and publishes the selected checked target only after the existing call checks. Ordinary object fields remain excluded by the module-owner binding guard. Read-only review found no blockers and the guarded Debug native build passed.

A repeated ordinary cold-source 19-path diagnostic validated all 1,000 response bodies and headers and exited normally. Eligible function records increased from 149 to 257; indirect-call rejection records fell from 120 to 1. All eight traced route-local `text` declarations are now eligible. `safeRequestId` is now rejected for global access rather than indirect calls, exposing the next genuine capability boundary. All 44 submitted functions compiled; no compilation failure was recorded.

These are capability/diagnostic results, not CPU shares or benchmark speedup. Namespace overload/shadowing/invalid-argument regression gates and uninstrumented five-strategy comparisons remain required.

- [Qualified application result](../plan/evidence/cpp-module-target-coverage-2026-10-02.json)
- [Raw coverage events](../plan/evidence/cpp-module-target-coverage-2026-10-02.jsonl)

## Focused product regression checkpoint

`cppModuleTarget.vj` verifies a static namespace call and a first-class host callback, returning 42 through the ordinary Debug command. `cppModuleTargetInvalid.vj` is rejected during semantic checking with an argument-type diagnostic. Both gates pass.

`cppModuleTargetShadow.vj` shadows the imported module with an integer. It currently reaches backend rejection (`source type graph has an invalid child table`) rather than a semantic member error. This is not a passing shadowing gate. Investigate the semantic binding/type owner before freezing the next five-strategy stage. No performance conclusion follows from these fixtures. [Raw fixture outcomes](../plan/evidence/cpp-module-target-fixtures-debug-2026-10-02.json).

The shadowing defect was traced to a non-struct member fallback that looked up module-like names and bare member names despite the lexical receiver being a value. That fallback was deleted; resolved module lookup retains its earlier owner. The Debug build and read-only review passed. Static module/callback, invalid-argument and shadowing fixtures now pass their specific gates; both negative fixtures reject in semantic checking before Phase 3. The 19-path ordinary Debug application also requalified all 1,000 bodies and headers and exited normally after this deletion. Five-strategy ReleaseFast comparison is pending.
