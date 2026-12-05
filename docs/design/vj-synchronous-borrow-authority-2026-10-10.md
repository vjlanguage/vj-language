# Synchronous Borrow Authority

Status: rejected after equivalent product performance validation.
Implementation was restored to the preceding accepted source generation.
The design and intermediate correctness records below are historical evidence.

## Confirmed execution chain and diagnostic limits

The current ordinary telemetry program invokes approximately 2,038 shared C++
synchronous helpers per timed valid response: 708 literal, 683 String, 389 tagged,
206 array and 51 record helper calls. Direct native record projections bypass
these scopes. Managed call/return scopes count approximately 152/153 per response.
Counts include startup/qualification and are normalized approximately.

Two reversed-order same-binary five-second pairs pass independent replay.
Profiling raises CPU 5.69–6.26%. Sampled intervals overlap, and clock calibration
is 83 ns. Family raw estimates plus clock sensitivities are not exclusive CPU
shares or expected speedups. Combined recurring synchronous execution remains a
material candidate after the prior 24.95% resolved-operation intervention; the
complete 7.21× remaining CPU cause is not established. Call/frame ownership needs
separate investigation and redesign; this change does not eliminate those calls.

Source inspection confirms that each synchronous operation independently checks
thread affinity, busy state, program/function/instruction identity, frame layout
and reference authority, enters mutable scratch ownership and exits it. The
activation and physical registered frame already establish a noncollecting
execution envelope. Immutable plans alone did not retain that runtime authority
through the whole envelope.

## Mechanisms and comparison

[Swift ownership verification](https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md)
preserves an enclosing guaranteed lifetime before lowering. VJ can bind scratch
and concrete runtime authority to a lexical execution borrow, without adopting
Swift ARC or changing source ownership semantics. This requires explicit dynamic
boundaries and no escaping borrowed values.

[V8 Sparkplug](https://v8.dev/blog/sparkplug) shares admitted frame representation
and builtins while precompiling static execution work. VJ must also preserve runtime
frame authority across helper calls; repeated independent boundary admission
inside one noncollecting physical invocation is avoidable. This does not justify
removing dynamic checks or importing V8's moving-GC model.

| Option | Disposition |
| --- | --- |
| Remove owner checks from public helper entry | Reject: no replacement admission authority |
| Add per-family trusted flags | Reject: mutable assertions do not prove lifetime/root ownership |
| Add another opcode/type cache | Reject as the next boundary: private plans already retain static facts |
| Acquire one lexical runtime/scratch borrow and share it across helpers | Selected: addresses all helper families through their common owner |
| Replace managed call/frame storage simultaneously | Defer: different escaping/lifetime and cancellation contracts require their own design |

## Boundary and ownership

The session is the sole constructor of a move-only synchronous borrow capability.
Acquisition verifies exact function/frame layout, runtime reference identity,
thread affinity, idle root manager and idle aggregate/host scratch. The capability
retains a lexical frame pointer and its session execution context; it cannot be
created through a public trust annotation or raw span.

Acquire lazily on the first synchronous helper within a physical native/reference
frame invocation. Retain aggregate and host scratch exclusion through that
invocation, and release through noexcept RAII before the frame borrow ends.
Neither capability nor scratch can cross yield, IO, allocating boundaries,
collection, source callbacks, suspension, cancellation or a job switch.

The generated invocation envelope receives a continuation that creates its native
no-unwind helper wrapper under the capability's lifetime. Helpers authenticate
exact plan/catalog identity within the selected function and use private shared
computation. Public independent aggregate/String entry points keep complete owner
admission; they call the same computation and are genuine external boundaries,
not alternate production selectors.

## Invariants and failure

- Program plans and heap/reference/root owners remain retained by activation and
  session; the borrow itself creates no owning cycle and performs no allocation.
- At most one synchronous borrow uses this session's aggregate/host scratch.
  Reentry from custom validators or another activation must fail before mutation.
- Descriptor copies and foreign catalogs fail exact generation/address checks.
  Runtime dynamic initialization, indices, active tags, optional presence,
  concrete references and resource lifetimes retain their current checks.
- Generated scalar/direct projection writes may occur between helpers. No
  canonical value view survives a helper return; the borrow is frame authority,
  not proof that a particular prior value remains unchanged.
- Borrow acquisition publishes scratch ownership only after every failure-prone
  check. Failed acquisition must leave both owners idle. No helper is invoked
  when acquisition fails.
- Error/cursor/result commits and phi/quantum/root-map coordinates are unchanged.
  There is no fusion across an effect or failure boundary.
- Native exceptions never unwind generated frames. Capture them in the current
  native wrapper, release the synchronous and frame borrows, then propagate.
- Destruction checks the owning thread and exact active scratch state; it cannot
  allocate, invoke callbacks or throw. Optional/move operations transfer sole
  release responsibility.

## Acceptance and expected effect

Expected direction: fewer repeated runtime-owner checks and scratch guards per
ordinary response. Magnitude is unknown; acquire/release and capability dispatch
can add overhead, especially for one-helper segments. Measure source/artifact
startup, CPU, throughput, p95, RSS and code/catalog effects. Never count probe
clock sensitivities as a performance gain.

Cover reference/native parity, copied/foreign plans, same-owner nested acquisition,
public helper reentry, exceptions, failed acquisition recovery, empty/one-helper
segments, zero/multiword/reference results, GC boundaries, quantum, cancellation
and ordinary source/artifact behavior. Run normal and sanitizer regressions and
the unchanged three-round equivalent product comparison. Reject or revise the
causal premise if the real improvement is weak.

This is core execution work for backend services/automation. An explicit lexical
capability helps agents verify and repair ownership boundaries, with a complexity
cost in the native continuation/envelope contract. No new source-language feature,
platform responsibility, Rust edit or benchmark-only policy is introduced.

## Startup evidence limit

Two traced controls place full semantic checking at 4.856/5.192 ms, checked lowering
at 1.535/1.661 ms, program admission at 0.443/0.449 ms and component admission at
0.560/0.577 ms. Child trace elapsed through component admission is 8.235/8.849 ms;
external first health is 23.646/25.089 ms. Clock origins, launch, main execution,
listener readiness and polling are not fully reconciled. Nested lowering scopes
must not be summed with their parent. There is no matching preceding-generation
trace here, so the source startup median increase is not causally attributed.

Evidence: [family diagnosis](../plan/evidence/resolved-family-probe-diagnostic-1791595233741937000/family-attribution.json) (unavailable),
[paired acquisition](../plan/evidence/resolved-family-probe-diagnostic-1791595233741937000/validation.json) (unavailable)
and [source/restoration](../plan/evidence/resolved-family-probe-source-1791595141060754000/probe.json) (unavailable).

## Migration checkpoint: private shared computation

Aggregate and String public execution entries now delegate to private shared
computation methods. Their exact plan/frame/reference admission and RAII scratch
guards remain in the public entry. The session is the only additional friend
for the forthcoming lexical authority; no caller currently bypasses admission.
Readonly C++ review approved this extraction. Twelve normal regressions passed in
[the retained acquisition](../plan/evidence/synchronous-borrow-computation-regression-1791596079912376000/validation.json) (unavailable).
The terminal source archive and product identities were authenticated; experiment-owned
generated products were retired (68,776,446 bytes). Sanitizer and ordinary product
acceptance for the completed capability remain pending.

This is an implementation prerequisite, not an acquired capability or measured
speedup. Next replace per-operation scratch acquisition with one move-only
capability created inside the physical frame borrow. The native exception
envelope must release it before physical borrow retirement and rethrow.

## Capability candidate and review findings

A lazy, move-only synchronous capability is connected to both native and reference
physical frame invocations. Acquisition owns aggregate and host scratch together.
Private computation preserves exact plan identity and dynamic value validation.
The native provider continuation destroys the capability before the physical frame
borrow ends; captured helper exceptions propagate only after that envelope exits.

The initial twelve normal suites passed, but readonly review rejected acceptance:
thread rejection followed a mutable owner read, and same-capability execution
lacked a recursive-use guard. The next candidate adds thread-first begin/execute
and exception-safe execution exclusion, plus foreign-thread and recursive tests.
Further review identified premature mutation in move construction and mutable
reads preceding thread checks during destruction. Complete the thread-first
lifecycle before claiming capability acceptance. Normal suite success alone is
insufficient. Sanitizer, native exception envelope coverage, ordinary product
correctness and paired performance remain pending. No speedup is claimed.

## Thread-first lifecycle correction

Move construction now initializes an empty destination, checks the source immutable
thread identity, rejects active execution, and only then transfers ownership.
Destruction checks immutable thread identity before mutable execution/ownership
state. Scratch release likewise checks immutable thread identities first. The
interrupted preceding acquisition has no live execution handle or matching process
and is retained as unsuccessful, without inferred acceptance from partial logs.
Fresh normal acquisition: `synchronous-borrow-lifecycle-regression-1791596579169657000`.

Final lifecycle source review approved the thread-first correction. Twelve normal
regression suites passed with authenticated unchanged source pins in
[the fresh acquisition](../plan/evidence/synchronous-borrow-lifecycle-regression-1791596579169657000/validation.json) (unavailable).
This is component correctness evidence, not ordinary product or performance
acceptance. Keep generated products leased for the next validation stage.
Two rejected generations retained verified source archives and logs while their
owned generated products were retired, releasing 137,731,189 bytes in total.

## Sanitizer and generated exception acceptance

Twelve ASan/UBSan suites passed in
[qualification](../plan/evidence/synchronous-borrow-sanitizer-qualification-1791597017149022000/validation.json) (unavailable).
The initial sanitizer acquisition failed before tests because macOS ASan rejects
`detect_leaks=1`; its failures remain retained. The supported qualification uses
`detect_leaks=0` and UBSan halt-on-error. Leak detection is unaccepted.

A new correctness gate executes the actual baseline machine entry and injects a
throwing synchronous helper inside a session-owned borrow. It checks the sentinel
exception, exact instruction 2, HelperRejected exit, uninitialized destination,
and reacquisition of both physical frame and scratch after propagation. Both
normal and sanitizer builds passed
[the qualified gate](../plan/evidence/synchronous-borrow-native-exception-qualified-1791597116842797000/validation.json) (unavailable).
Fixture and invocation share `VJ_CPP_COMPONENT_BASELINE` qualification; review
approved the guard. Reference-only ports retain portable borrow tests but have
not been executed in this acquisition. Production sources were unchanged by
these additional test gates. Ordinary product correctness and paired performance
remain pending; no runtime speedup is claimed.

## Final disposition

Equivalent three-round source CPU regressed 4.99%, artifact CPU 5.78%, and
throughput fell. Normal, sanitizer, exception and ordinary product gates passed,
but these do not establish a performance benefit. The implementation is rejected
and seven exact prior source files restored. Retain this record to prevent
reintroducing the same unsupported causal premise. Capability-specific exclusive
CPU costs remain unmeasured; the result establishes net regression only.
See [comparison and restoration](../plan/evidence/synchronous-borrow-performance-stage-1791597306442909000/derived-comparison.json) (unavailable).
