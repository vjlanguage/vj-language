# Coordinated execution tiers acceptance

This audit accepts original final condition G3 for the current qualified macOS
arm64 product: the five mechanisms operate as coordinated tiers. It does not
accept full language/package semantics (G4), full lifecycle correctness (G5),
performance (G6/G7), or complete final-goal evidence (G8).

Current acquisition: `docs/plan/evidence/generation-lease-20261018T141108Z/`.
The scoped acceptance must exist and bind exact current Fast/Safe products before
this disposition is credited. Both current promotion acquisitions completed with
six passing source/program/AOT target cases each; product/database, representative
services and computation cancellation/shutdown acquisitions also completed.

## Shared contract and execution proof

| Original coordination requirement | Current structural and runtime proof |
|---|---|
| One checked program, value and ownership model | ComponentJobRuntime::create builds tiers, operation/host executors and scheduler from one CheckedComponentProgram and the same heap/reference/root/task/environment/module owners. Native frame operands use the admitted frame shapes; artifacts restore that same owner. |
| Typed cold execution and native baseline | Ordinary non-AOT cold execution begins with the typed checked cursor; feedback publishes the native catalog without replacing the runtime. Packaged AOT may enter native code after initialization without waiting for hot feedback. Real source services and targeted profiles record typed and baseline work. |
| Feedback-driven JIT and trace | Function versions and trace regions are published inside the same native catalog and checked generation. Current target cases prove actual target JIT and trace work; real Blog source/program/AOT records actual trace instructions after the frame-shape repair. |
| Optional checked AOT package | Checked artifact admission hydrates the native image into the same catalog/runtime contract. Current AOT services show artifact loading, AOT admission and optimized package execution without source compilation. Cold AOT tests prove code availability before hot feedback and initializer-once behavior. |
| Common scheduler, cursor and fallback boundary | Five-lane product test conserves exactly13 charged checked units, resumes partial callees, validates result42, permits an independent peer and cancels the partial parent. It requires actual tier/trace work. Small-quantum trace, one-step host handoff and scalar commit tests cover common checked-loop recovery without prefix replay. |
| Common roots and host effects | Tier selection acts on the existing managed frame; CallActivation returns to ordinary managed execution. Host one-effect and managed reference/allocation/root tests run in the current product suites. There is no second native heap, host executor or scheduler. This proves shared machinery, not exhaustive GC/effect correctness. |
| Common cancellation, shutdown and retirement protocol | All tiers return Yield/boundaries to the same scheduler and request scope. Current18 HTTP computation observations cover three lanes and cancellation/abort-drain/complete-drain with84 validated responses. Background publication/retirement, incompatible-image fallback and HTTP generation handoff tests run in both current product suites. The new lease test adds131072 successful concurrent admissions across256 replacements per product and retained-lease drain checks. |

An independent C++ reviewer inspected the shared source boundaries and tests and
found no concrete unmet original coordination clause in this qualified product
and population. Positive counters alone were insufficient; the result also relies
on common owner/cursor/budget source and non-counter handoff, effect, cancellation,
retirement and fallback checks.

The earlier G3 gap included zero representative backend trace work. That gap now
has actual execution evidence. The newly reproduced lease race also has an owning
repair and current qualification. Requiring undefined universal combinations or
complete semantic invalidation/lifecycle acceptance would merge G4/G5 into G3;
those original conditions remain independently open.

## Exact limits

- Every application need not execute every tier; AOT remains optional and each
  eligible function may remain in a lower tier. The evidence distinguishes actual
  execution, publication, fallback and unavailable mechanisms.
- This is coordination acceptance on the current products and workloads, not a
  universal correctness proof or a release claim for untested platforms.
- Full package/deoptimization/invalidation semantics remain G4 obligations.
  Full GC/effect/lifecycle race coverage and historical reset attribution remain G5.
- Startup, throughput, p95, CPU, memory, uncertainty, Node ratios and expected
  speedup remain unknown. No Node comparison ran; complete correctness is false.
- This audit adds one original final-condition acceptance, G3. It does not
  represent an effort percentage, remaining-work estimate or delivery date.
