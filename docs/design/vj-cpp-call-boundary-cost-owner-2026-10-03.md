# C++ Call Boundary Cost Attribution

Date: 2026-10-03. Status: instrumentation implementation in progress; no performance gain or new product qualification.

## Decision

Before replacing the common call protocol, measure target resolution, late body admission, signature checking, ABI argument conversion, native dispatch, native result decoding, async root publication, scheduler spawn, synchronous activation construction and external entry decoding. Extend the existing execution census rather than select an alternate execution path. Counters belong to the immutable program function table and its serialized runtime owner; disabled collection performs no clock reads or output work.

The call boundary and native dispatch/scheduler spawn are explicitly inclusive intervals. Other named sections are sequential children; external entry decoding belongs to the callee and can nest inside scheduler spawn. Do not sum enclosing intervals and nested children. An attempted section increments its count even if execution rejects an input. Thread CPU availability and valid interval count are explicit; unavailable clocks do not imply zero cost. Clock/counter overhead remains in diagnostic timings. No per-request or instruction-level attribution is inferred from aggregate function counters.

## Ownership and acceptance

The observer retains no activation pointers across stack relocation, performs no allocation in its timed scopes, and shares the census output lifecycle. Candidate body publication, dynamic callable validation, root enumeration, result admission and Task settlement are unchanged. The old source generation and qualified five-policy products remain frozen for controls. Run assertion-active components and ordinary applications, reject invalid output paths before application effects, require review, then rebuild all five products and establish disabled-observer equivalence before transferring scores. Diagnostic acquisitions are excluded from comparative scoring.

This stage supplies selection evidence for a canonical checked call plan and scheduler action ABI. It does not implement full AOT, remove runtime checks or defer static checking. Existing successful Node comparisons do not qualify this new source generation.

## Component and build qualification

The observer passes the assertion-active typed component with collection disabled and enabled. The enabled run emits 77 parseable function records and exercises real direct, indirect, async spawn, root publication and entry decoding. Full Debug component qualification passes 58/58. Five ReleaseFast products and fifteen ordinary route ownership checks pass. Read-only C++ review approves retained counter lifetime, disabled-clock behavior, early-return closure and JSON emission. Exactly one C++ source differs from the previous frozen generation; Rust/Cargo and workloads are unchanged.

Generated native call sites are not separately partitioned by these interpreter counters; their work can be contained in nativeDispatchInclusive. boundaryInclusive contains its named children, and callee entryDecode can nest inside dispatch or spawn. Zero counts do not prove an unobserved operation has zero cost. Real-workload diagnostic collection is in progress; no new comparative performance scores are available.

## Complete-timing acquisition and correction

Fifteen terminal diagnostic acquisitions across five policies qualify 450,000 responses and graceful exits. Native records 860,283 interpreter call-boundary attempts in each 30,000-response acquisition, including application initialization, readiness, warmup, load and shutdown. The highest native caller counts include applyApiPolicies (150,100), dispatch (120,080) and handlePost (83,740). These are whole-lifecycle attempt counts, not per-request attribution, and do not establish unnecessary work or the largest CPU cause.

Native target, body-admission, signature and argument/decode intervals average approximately 105–128 nanoseconds per observed attempt. These short intervals include clock overhead; they cannot prove their exclusive production cost. Enclosing native dispatch and scheduler spawn include required execution and nested observations. No raw diagnostic score qualifies comparative performance. The complete-timing source, products, raw records, scripts and summary remain frozen under the corresponding evidence archive.

The correction retains all attempted-phase counts but clocks only an approximately one-in-256 deterministic multiplicative sequence per function/phase. JSON separately reports timedAttempts and cpuSamples, with cpuSamples <= timedAttempts <= attempts. Unsampled and disabled scopes perform no clock reads. Sampled wall/CPU sums are not total costs; deterministic sampling can correlate with phases or workloads and does not establish unbiased confidence intervals. Timer floor and complete generated-site coverage remain explicit limits.

The sparse candidate passes disabled/enabled assertion-active typed component checks and read-only C++ review. Its small component fixtures emit 77 records and 231 attempted sections with zero selected timing samples, which is expected and does not imply zero CPU cost. Full Debug qualification passes 58/58; five ReleaseFast products and fifteen route checks pass in zig-out/performance/cpp-call-cost-sparse-observer-2026-10-03. Sparse real-workload acquisition is running. Current comparative scores remain unknown. Reacquire real-workload sparse records and a frozen disabled-observer control before making performance claims or choosing the call/action replacement.

[Archived complete-timing observations and exact frozen source](../plan/evidence/cpp-call-boundary-cost-owner-2026-10-03/README.md) (unavailable).

## Sparse terminal evidence and next root boundary

The sparse generation completes all fifteen ordinary diagnostic acquisitions: 450,000 validated responses and normal exits, frozen source/product/resource identities verified. Native and AOT each record exactly 105,861 attempted async root-publication/spawn sections per acquisition, with 408 selected timing samples; callee entry decoding records 135,882 attempts and 525 selected samples. Native sampled CPU medians are 0.260131 ms for async roots and 0.254254 ms for inclusive spawn; AOT medians are 0.258126 and 0.246679 ms. These are sampled sums, not full-lifecycle costs or guaranteed savings. Counts include startup/readiness/warmup and shutdown. Native signature attempts differ from complete timing because compilation/dispatch policies have timing-dependent behavior; do not treat the two generations as identical call traces.

A source audit identifies a concrete handoff mismatch: the async caller flattens active roots into VjValue arrays before invoking spawn. The built-in enqueue_callable_task validates that nonempty roots have a pointer, but does not read or retain their contents; it separately creates the child execution and records child frame roots. That unused transfer is a confirmed mechanism, not proof that arbitrary embedding callbacks can omit roots or that collection cannot occur during materialization. The replacement must define a general borrowed root-source contract, explicit collection points, callback lifetime and scheduler publication transaction. Do not add a built-in-only omission branch or discard embedding root requirements.

LLVM [GC safepoints](https://llvm.org/docs/Statepoints.html) tie live reference availability to legal collection points. Borrow that invariant, not LLVM moving-pointer machinery: VJ uses authenticated handles and must preserve its own collector and Task ownership. Before changing spawn ABI, enumerate all collection-capable calls during body materialization, child construction and publication; require forced-collection, closure/shared-cell, external callback, failure/retry and independent-instance acceptance. Then compare frozen products through unchanged ordinary workloads. Startup materialization and full native coverage remain separate deliverables.

[Raw sparse records, summaries, commands, identities and review](../plan/evidence/cpp-call-cost-sparse-observer-2026-10-03/README.md) (unavailable).
