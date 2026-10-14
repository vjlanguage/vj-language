# Checked Call Boundary Investigation

## Sustained calibration and residual value flow

The later 15-second, one-round acquisition is retained at
`../plan/evidence/telemetry-sustained-1791517152725186000/`.
Independent replay v2 validated all 587,830 responses and rederived CPU,
throughput and p95 from retained records. Replay binds the acquisition,
lane captures and client summaries to exact hashes; the closeout verified
those identities and normal process retirement. Retained evidence occupies
11,446,424 bytes before the closeout receipt. Borrowed product generations
remain leased by the parent investigation; no generated product deletion is
claimed. Python source review approved diagnostic sealing.

| Lane | CPU per response, ms | Observed requests/s | p95, ms |
| --- | ---: | ---: | ---: |
| Ordinary source | 0.156929 | 6,237.67 | 4.603625 |
| Ordinary artifact | 0.155010 | 6,368.42 | 4.582833 |
| Node | 0.029897 | 26,579.79 | 1.017708 |

These are calibration observations, not stable acceptance. Node client
capacity remains unqualified. The CPU ratios are approximately 5.25x and
5.18x; they must not be compared causally with earlier short acquisitions
whose duration and collector differ. Startup and execution remain separate
investigations. Similar source/artifact execution costs indicate that
prebuilding alone does not remove the observed runtime cost.

The subsequent instrumented ordinary source diagnostic is retained at
`../plan/evidence/telemetry-value-flow-1791517814297962000/`.
Separate processes captured health-only and health plus 256 validated
32-event business requests. Both exited normally, without forced cleanup,
profile saturation, stale-copy rejection or backing detachments. Subtracting
the health-only counters yields 1,115 logical allocations per business
response: 411 String, 109 Array, 251 Record, 1 Bytes and 343 Variant. There
are 690 record-read primitive calls per response. Logical allocation counts
are not malloc counts or exclusive CPU percentages.

Current `ValueStore::Impl::copy` validates heap ownership/generation and
returns the same handle. It does not recursively clone backing storage.
Therefore a deep-copy explanation is contradicted by current source and
this diagnostic. JSON parsing materializes the recursive `JsonValue` enum
and `JsonField` records; quantify that materialization and admitted access
cost before changing ownership semantics.

[V8's property representation](https://v8.dev/blog/fast-properties) shares
shape metadata and can lower accesses to known offsets. VJ already has
checked layout identities, so introducing hidden classes is not itself a
solution. The transferable mechanism is using established layout proof in
execution rather than repeatedly rediscovering it. Native ingress and
foreign/stale handles still require validation. A proposed replacement must
preserve roots, mutation isolation, enum discrimination and error behavior;
counts alone do not justify removing those contracts.

Date: 2026-10-09
Status: Measured diagnostic bottleneck; replacement design pending implementation.
Scope: Current C++ native-baseline product and the fixed telemetry aggregation application.

## Evidence and limits

The fresh ordinary source product and Node each validated 10,000 identical load requests at concurrency 16, after the fixed correctness cases. In the uninstrumented short acquisition, VJ used 0.191254 ms CPU per valid response against Node 0.046458 ms (4.1167x), with throughput 5,188 versus 21,862 requests/s and p95 5.675 versus 1.338 ms. Launch to first valid health was 24.366 versus 48.180 ms. This is a short diagnostic, not sustained ten-round acceptance. Independent ready/listen time, artifacts, and filesystem coldness remain unmeasured.

Evidence owner: `../plan/evidence/mainstream-representative-baseline-20261009T024029Z/`. The compact `telemetry-short-load-summary.json` authenticates the uninstrumented compressed acquisition. The separate sample and census acquisitions are excluded from performance conclusions.

A one-second main-thread sample contained 722 observations, with 617 nested under execution stepping. Repeated managed-call callbacks, activation construction, ABI packing/decoding, and primitive/host dispatch appear throughout the execution tree. These inclusive observations overlap and include useful application work; they are not exclusive CPU percentages. JSON parser leaf observations alone do not explain the full gap.

The separate instrumented census records 6,503,471 managed invocation-boundary attempts across load, startup and qualification. It includes 932,332 entries each into substring and two sliceScalars functions; 702,045 entries each into two indexOf functions; and 330,322 entries each into byteLen and byteLength. Approximate call density is hundreds of managed boundaries per successful request. Counts are evidence of repeated work; sampled timing scopes include measurement overhead and must not be naively extrapolated or added to overlapping inclusive costs.

## Owning architecture

The selected replacement standard library is under `engine/stdlib/`, not the old `stdlib/` tree. Its string module contains thin forwarding functions: substring calls sliceScalars, which calls intrinsicSliceScalars; byteLen and indexOf similarly forward to intrinsic declarations. The census matches these chains.

The compiled continuation callback decodes the checked instruction, enters the shared invocation owner, prepares/publishes an activation, recursively enters execution stepping, and decodes runtime/primitive results. The invocation owner checks target identity, body admission and signature at each call. Full checking already exists before effects, but that does not by itself authorize dropping checks for dynamic targets or externally supplied values.

The historical generic-IR inliner operates a different representation and is not proof that the checked CFG product removes these forwarding boundaries. Do not restore generic IR to inherit that optimization.

## Mature mechanisms

- [V8 Sparkplug](https://v8.dev/blog/sparkplug) retains compatible frames while compiling away instruction decoding/dispatch. Shared builtins remain useful; calling a helper is not itself a defect. For VJ, compiled helpers should consume admitted operands rather than rediscovering the operation through the outer driver.
- [Lua execution source](https://www.lua.org/source/5.4/lvm.c.html) moves ordinary Lua calls between CallInfo frames inside one interpreter invocation. This is relevant to avoiding recursive C++ driver entry, with stack/continuation publication still required for suspension and errors.
- [Go inlining source](https://go.dev/src/cmd/compile/internal/inline/inl.go) and [Rust MIR inlining source](https://github.com/rust-lang/rust/blob/main/compiler/rustc_mir_transform/src/inline.rs) provide bounded callsite transformation mechanisms. Their policy/ownership models differ; VJ must preserve its checked values, copying and root-lifetime rules rather than transplant those rules.

## Alternatives

| Alternative | Mechanism | Cost and limits |
| --- | --- | --- |
| Bounded checked-CFG inlining | Remove small statically known forwarding boundaries generically | Must remap values/locals/source positions and preserve copy/evaluation semantics; bound expansion and cycles |
| Admitted native call descriptors and frame ABI | Execute compiled callees/helpers without rediscovering checked instruction/signature each time | Cross-engine change; must reconcile GC roots, suspension, handoff, errors and code publication |
| Rewrite library functions as aliases | Remove selected wrappers at source level | Changes declaration identity/API relationships and leaves the generic call problem; insufficient as the owning fix |

Investigate bounded checked-CFG inlining first as a generic mechanism for measured forwarding chains, then measure the residual before selecting a frame ABI redesign. This is a proposal, not an implemented decision or guaranteed speedup. Do not recognize string names, routes, telemetry data, or test fixtures in the optimization.

## Required invariants before implementation

1. Full static validation of every transitive imported body precedes optimization and effects.
2. Transform only statically authenticated targets with admitted bodies; retain callable declaration identity for first-class function uses.
3. Evaluate caller arguments exactly once and in the original order; preserve value-copy, aliasing and mutation semantics, including aggregate parameters.
4. Preserve runtime operation, error and allocation behavior. Root publication remains correct across each collecting helper, failure and suspension boundary.
5. Remap SSA values, locals, checked layouts and diagnostic provenance; validate transformed CFG before publication.
6. Bound cycles, nesting and total code growth. An ineligible call stays an ordinary language call, not a second product selector.
7. Share the transformed admitted program across ordinary source and artifact paths; establish artifact compatibility/versioning explicitly.

## Acceptance and next work

Freeze the sustained acquisition contract and collector before claiming parity. Inspect the exact checked tables of representative forwarders, then implement and validate the chosen generic transformation. Cover direct/indirect calls, chained/recursive delegates, aggregate argument copying, failures, collection, cancellation and source/artifact equivalence. Requalify the unchanged telemetry contract and the already accepted database workload on a fresh binary generation. Compare uninstrumented predecessor/candidate/Node results independently; census call reduction is structural evidence, not an overall speed claim.

Backend benefit: remove avoidable costs in ordinary reusable library calls. Agent benefit: one transparent checked transformation with structural eligibility and reproducible rejection diagnostics. Placement: checked compiler/execution admission, not application fixtures or special standard-library exports. Complexity is justified only by verified correctness and equivalent application gains.

## First transformation contract: transparent host delegates

The first implementation proves and composes single-block delegates ending at one host operation. Eligible bodies may load immutable scalar parameters, form callable identities, invoke once, and return that exact result. They cannot contain copying primitives, local stores, conversions, branches, captures, or suspension. Those bodies require a full inline transformation preserving their operations; they are not treated as transparent. Parameter order/permutation and repeated uses are composed through numeric SSA mappings. No module/function-name rule selects a candidate.

Original tables are fully admitted before transformation; transformed tables are fully admitted again before publication. Declaration identities remain intact. Host source and result-type metadata survive the transformation. Source and artifact owners share publication, and the pass is idempotent. No artifact schema or runtime ABI changes are introduced by this numeric table transformation. Existing artifacts still undergo their normal compatibility checks and full admission.

### Physical resource limits

The existing C++ 512-activation guard is a limit on allocated execution frames, not a selected language guarantee of 512 logical source calls. Removing a transparent frame changes resource use and may let a host operation execute where an unoptimized product exhausted that physical frame budget. This compatibility impact is intentional and must be disclosed; exact resource-exhaustion timing is not preserved. Ordinary results, explicit program/host failures, argument evaluation and root ownership remain required. Non-inlined recursion retains its physical safety guard; cyclic delegates are not folded. No logical-depth counter is added to recreate removed frames.

The accepted source-state records define complete static validation but do not define a fixed logical recursion-depth guarantee. This decision applies to the selected C++ product; it does not change Rust. Mature implementations also allow frame-eliminating transformations to affect stack resources; [Lua's manual](https://www.lua.org/manual/5.4/manual.html) explicitly describes tail calls reusing stack entries and their debugging consequences. VJ's transformation is not a promise of proper tail recursion or complete debugger parity.

### Validation required

Structural sanitizer checks cover argument permutation, repeated arguments, cycle rejection, copying/local/capture/async rejection, static target proof, metadata preservation and idempotence. Product qualification must still establish full checking, host failure behavior, first-class callable identity, immutable string results, source/artifact execution, and unchanged representative workloads. Any improvement remains unknown until measured on a freshly authenticated product.

## Candidate validation and residual (2026-10-09)

Fresh product SHA-256: `8116f9710336339f0cee7da5459edcdd815edfa892febbdf9ac4d60f920c8678`.
Evidence: `../plan/evidence/checked-forwarding-candidate-1791514984731894000/`.
The guarded product build and complete checked frontend target passed. The ASan/UBSan structural test passed; C++ review found no blocking issue under the explicit physical-resource contract. Source and ordinary checked-artifact telemetry runs each passed all 26 fixed cases and exited normally. A separate predecessor/candidate differential preserves first-class callable execution, Unicode slicing/search, and exact invalid-range host error output.

The instrumented managed-boundary count fell from 6,503,471 to 1,521,463 (76.6% fewer), with no entries into the measured substring/indexOf/byteLen forwarding functions. Declarations still exist. This demonstrates structural elimination, not an exclusive CPU cost attribution.

The first uninstrumented short pair measured candidate CPU 0.164450 ms/response against Node 0.049364 ms/response (3.33x), throughput 5,666 versus 20,286 requests/s, and p95 4.849 versus 1.485 ms. Candidate CPU is below the earlier 0.191254 observation, but one historical/candidate pair is insufficient to establish a repeated causal improvement. The transformation does not meet the CPU or sustained performance goal. Remaining cost cannot be assigned entirely to eliminated calls; profile the residual primitive/value/host boundaries before selecting further changes. Ten-round sustained controls, database regression, broader automation coverage, and experiment closure remain pending.

## Ordinary-path causal audit before further replacement

Current source still routes ordinary execution through CheckedProgramSession.
The full-component session is a separately tested replacement; its correctness
does not demonstrate repair of the ordinary workload. This integration gap is a
confirmed delivery problem, not a measured explanation of the runtime CPU ratio.

Offline reanalysis of the authenticated retained 1,478-observation sample splits
the 368 JsonValueHost observations into 19 under yyjson parser symbols, 291 under
ValueStore construction/access, and 58 other JSON work. These disjoint subtree
counts conserve the JSON total. A type name in a signature is not a parser symbol.
The result favors investigation of post-parse representation/publication over
replacing the mature parser. It does not measure exclusive CPU time or predict
the replacement gain. Runtime callback ancestry covers 1,129 observations,
including useful callee work; this inclusive total must never be called overhead.

Current source also rules out two proposed explanations: ValueStore handle copy
is not a recursive clone, and ExecutionSession disables per-host-call full-stack
root snapshots. Neither is an owning fix for the current selected product.
Repeated UTF-8 validation exists, but the recognized string subtree accounts for
66 observations in the earlier partition; it is insufficient evidence to select
text scanning as the sole explanation of the whole gap.

The fixed applications implement different internal algorithms. VJ validates
duration text with a substring/indexOf loop and enumerates ordered JsonField
records; Node uses a native regular expression/Number and object property access.
The external contract can remain equivalent while internal work differs. Those
costs must be distinguished from engine overhead. Do not change the scored
workload or call a diagnostic algorithm change an engine improvement.

The representation fix must consume checked layouts throughout actual frames,
calls, aggregate construction/access, native ingress and result publication.
Removing wrappers or optimizing one parser cannot establish that end-to-end fix.
Complete the missing native/callable ownership boundaries, replace the ordinary
owner without a permanent boxed adapter or alternate selector, then requalify
unchanged source/artifact workloads and compare exact current generations.
Native completion transport is an integration prerequisite, not an independently
confirmed throughput bottleneck. Current startup attribution remains separate;
historical generic-IR costs must not be recycled as a current explanation.

Evidence: `../plan/evidence/ordinary-root-audit-1791542039157550000/`. No code was changed, product rebuilt or
performance acquired during this audit; runtime repair and causal benefit remain
unproved. The goal remains open.
