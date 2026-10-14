# AOT Object Code-Generation Policy Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and retained with measured tradeoffs.

Ten short-load controlled pairs support 34.63% lower CPU per response and
14.08% lower end RSS. Five longer pairs instead show 4.46% lower throughput
and 4.16% higher p95, with no established CPU change. All five current products
pass sampled short-load gates, and the longer AOT metrics stay within the
initial Node boundary. This is a compilation-policy correction, not a claim
of uniformly faster execution. See the [complete measured report](vj-cpp-aot-codegen-policy-five-result-2026-10-02.md).

## Cost and root cause

Six ordinary source diagnostic runs place approximately 91% of AOT compilation
thread CPU in machine code generation. CFG copying, checked validation, target
setup and object loading do not explain that cost. The worker creates a FAST
symbol session, but object emission does not set its target code-generation
level. Native IR emission honors the session policy; object emission silently
uses the target builder default. See the [phase attribution](vj-cpp-aot-phase-attribution-2026-10-02.md).

## Selected owner and alternatives

The declared compilation session owns the initial code-generation policy.
Every object unit must map FAST to LLVM None and OPTIMIZING to LLVM Default,
just as the IR compiler does. Standalone object emission, which has no session,
retains its existing optimizing target default. No new flag, route selection,
cache, reduced workload or hotness threshold is introduced. AOT still emits
and links real relocatable objects. Complete static checking remains before
effects; the scheduler, ABI, stable source identities, publication and resource
lifetimes are unchanged. This does not implement full application AOT or a
portable warm artifact.

Eager all-function object generation was measured and rejected. Reusing target
machines or combining units attacks smaller measured costs and is not selected
first. A direct architecture-specific emitter may reduce compilation cost, as
illustrated by [V8 Sparkplug](https://v8.dev/blog/sparkplug), but requires explicit
instruction, frame, root, error and platform contracts. LLVM None is an initial
code-generation policy, not a direct-emitter implementation. The
[LLVM code generator](https://llvm.org/docs/CodeGenerator.html) documents the
instruction-selection/register-allocation/emission pipeline and different
allocation policies.

## Tradeoff and acceptance

Less optimizing machine code can cost more runtime CPU. Test shared object
ownership, checked ABI, function identities, recursion and retained lifetimes
under both policies, and retain standalone object/linker tests. Build all five
ordinary products and validate modules, uncalled-body rejection and lifecycle.
Compare ten previous/new AOT pairs with Node controls on the fixed 10,000-request
workload, then compare longer 120,000-request runs at the same concurrency and
semantic contract. Report every metric and intervals. Attribute compiler work
separately; do not subtract its whole-job interval from timed load CPU. Retain
the candidate only if the measured tradeoff supports it; otherwise restore the
prior policy and record the rejection.
