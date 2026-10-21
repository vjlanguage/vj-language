# Cold admission of checked precompiled code

Date: 2026-10-17. Status: design before implementation.

## Baseline and mature comparison

Current producer494bd3b44115d8409d57f231aa4ae35bb4b89ba11e84a90ec2cd189ed423c9e0
admits a native AOT image but requires native hotness before entering any catalog,
and JIT hotness before choosing its already-published optimized owner. Ordinary
Express AOT diagnostics record1744 checked instructions and zero native work;
Blog API eventually uses52053 optimized instructions after hot feedback. This is
attribution of withheld prepared code, not a measured CPU/startup slowdown.

.NET Native AOT compiles at publication time and does not require runtime JIT:
https://learn.microsoft.com/en-us/dotnet/core/deploying/native-aot/ . V8 Sparkplug
uses interpreter-compatible frames to keep execution state available across tiers:
https://v8.dev/blog/sparkplug . VJ already has one checked cursor/frame/value/root
contract and a packaged native catalog. Availability of that existing code must
not be confused with feedback justifying new compilation.

Compare lowering the global native/JIT thresholds with separating precompiled
availability from compilation feedback in the shared owner. Select the latter.
Source and ordinary checked-program promotion thresholds remain unchanged.
AOT uses the existing catalog after the existing post-initialization enablement.
No synthetic feedback, warmup calls, alternate runtime, selector or adapter.

## Boundaries and invariants before implementation

- ComponentExecutionTiers owns the decision. Packaged native eligibility requires
  the existing aot_package flag and an available catalog on this checked owner.
  It is not granted to an ordinary owner merely holding eagerly compiled code.
- A newly created owner remains execution-disabled through all initializers.
  ComponentProductSession enables the existing owner only after successful
  initialization. Failure/unwinding still faults the accepted activation.
- After that boundary, first root/callee admission and later progress refresh may
  select packaged native code without consuming a hotness threshold. Record the
  ordinary real entry sample exactly once; do not forge samples or hot events.
- Source/program baseline, JIT and trace thresholds and background work budgets
  remain feedback-driven. AOT code availability alone does not schedule JIT/trace
  or introduce a synchronous compiler pause. This change does not alter image
  decoding, validation, relocation or existing emitter-revision fallback.
- TypedSlot policy continues to forbid native execution. NativeBaseline policy
  can use the same packaged catalog through its existing baseline route, while
  retaining its prohibition on optional JIT/optimized routing. Full policy may
  select the already-published packaged optimized route from its first entry.
- Retired owners cannot re-enable native execution or publication. Existing
  atomic catalog lifetime/pinning and post-selection retirement checks remain.
  A frame keeps its exact checked words/flags/cursor/remaining quantum; no replay.
- Native unsupported operations, allocation/root safepoints, host effects and
  strict borrowed-callee proofs retain their existing boundaries. Fallback enters
  the same typed-slot cursor. No whole-function eligibility bypass is added.
- No new thread, root, Task, scheduler, GC owner or artifact schema. No allocation
  or background compilation is needed to ask whether packaged code is eligible.
  Failed code acquisition/retirement still falls back under the existing contract.
- Updating the implementation invalidates prior producer evidence. Rebuild packages
  from the final producer, preserve previous failure records and reject old-generation
  artifacts. The original unresolved reset acquisition remains independent.

## Migration and acceptance

Add an early maintained C++ regression on the unmodified owner: with a real compiled
catalog, require pre-enable rejection and immediate post-enable AOT availability,
first entry, optimized route and progress without hot feedback. Require ordinary
owners to remain cold, JIT/trace candidates to remain cold, TypedSlot/NativeBaseline
policy limits and retired-owner rejection. Retain first baseline failure before
changing production. Update the old AOT lifecycle assertion that demanded warmup;
keep the ordinary feedback threshold test rather than discard its coverage.

Run the first counter product entry and later submit under AOT, requiring101 then111
without duplicate initializer effects, and retain existing initializer failure/OOM,
accepted activation unwind, GC/root, scheduler and host-effect tests. Run Fast/Safe
prelude/product/database/GC/scheduler/cost-profile gates. Fresh initializer30,
import78, authority10, promotion6, unprofiled services240 and diagnostic services240
must pass on the final generation. Each representative AOT entry must now record
actual optimized instructions without extra warmup; source/program observations
remain separate. Bind all current producer/source/package/evidence identities.

Backend/automation benefit is using checked precompiled code on short-lived tools
and cold service work. Agent benefit is separating code availability from compilation
feedback at one owner. Placement is shared runtime tiers. Complexity is a narrow
eligibility rule replacing inappropriate hotness checks for already built AOT code.
Numeric improvement remains unknown. No complete five-tier, startup, throughput,
latency, CPU or memory acceptance follows from instruction counters alone.


## Native indirect call-site admission discovered during qualification

The first eligibility implementation passes Fast/Safe and initializer30, but the
maintained import/prelude CLI gate fails callableAssertion-aot with SIGSEGV (-11),
empty stdout and stderr. Direct Assert and source/program callable Assert report
the expected diagnostic. Retain this producer and failing package separately.
The debugger attempt times out without a captured stack; no stack attribution is
claimed and no matching inferior remains. Source provides the admission difference:

- Typed CALL_INDIRECT calls ensure_call_site before scheduler selection.
- Native direct calls call ensure_call_site before using their published site.
- Native indirect calls invoke select_indirect_impl without publishing the lazy
  site. A native callable then dereferences its missing site signature.

The old warmup requirement incidentally let the checked loop publish the site.
Do not restore that requirement or special-case Assert. The native indirect helper
must perform the same owner-level lazy call-site admission immediately before
selection. On false admission, return Rejected with its original diagnostic;
exceptions retain the existing native exception channel and scheduler settlement.
Unsupported targets still hand off to the same checked cursor, without replay.

The call-site publisher owns construction/rollback and immutable metadata lifetime;
the helper owns no new site/cache, frame, root or scheduler. Publication may allocate
or fail; do not misclassify failure as an unsupported callable. This preserves the
strict borrowed-callee proof after selection and fixes every native indirect entry,
not only cold AOT. The existing ordinary CLI regression is the red baseline. Require
its exact expected Assert diagnostic, no later stdout effect and the full78 checks
after repair. Rerun fresh Fast/Safe and all applicable real workloads on the final
producer. The first eligibility generation and its passing suites remain historical
scoped evidence, not final replacement acceptance.

## Qualification update (2026-10-18)

Implemented and verified in the declared scope. See
[the current audit](../plan/vj-final-goal-audit-2026-10-18-cold-aot.md)
for final producer identity, fresh Fast/Safe and service evidence, and remaining
goal-wide gaps. Earlier failures remain retained; no performance acceptance is claimed.
