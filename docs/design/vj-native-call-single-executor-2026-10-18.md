# Retire C++ instruction evaluators hidden inside native calls

Date: 2026-10-18. Status: boundaries and acceptance before implementation.

## Baseline, attribution and alternatives

Producer7e930714122db88607d88b5d4aa467b141ee50911db43129aa30371ec45538e4
ordinary Blog API profile records2046 nativeLinearBodyCompletions (also counted
inside2046 linearFrame completions),1513 actual machine calls, and zero scalar
leaf completions. These are nested diagnostic counts, not additive workloads or
CPU performance ratios. The retained exact profile is baseline-blog-cost.json.
Source defines three distinct C++ opcode evaluators inside ComponentJobFrames:
run_native_scalar_leaf_call, run_native_linear_body_call (recursive CFG loop) and
run_native_linear_frame_call (temporary-frame instruction loop). They duplicate
scalar arithmetic, branches and operation dispatch already owned by advance and
the shared typed kernels. Their presence is a confirmed owner duplication, not a
claim of a newly observed response mismatch.

Sparkplug shares interpreter-compatible frames and builtins instead of adding
another C++ semantic interpreter: https://v8.dev/blog/sparkplug . Lua makes C-call
continuation constraints explicit: https://www.lua.org/manual/5.4/manual.html#4.5 .
VJ selects its existing durable checked frame when the actual machine call cannot
complete. These sources motivate ownership/continuation boundaries, not identical
Lua/V8 language semantics or a measured performance benefit.

Keeping manual loops or hiding them behind a new template/API preserves duplicate
execution owners. Retire all three and their dispatch sites. Keep actual emitted
machine calls under their existing strict transitive borrowed-callee capability
proof. Other synchronous direct/indirect calls push the already-owned checked
frame and continue through the same scheduler turn. No independent fallback VM.

## Invariants and failure/lifetime boundaries

- Checked body, value layouts, root enumeration, module state, package identity,
  effects, cancellation and scheduler remain unchanged. Native Unsupported resumes
  the existing exact rooted cursor; no prefix replay or second eligibility cache.
- Pure borrowed machine calls retain strict native_direct_call_eligible proof and
  catalog lifetime. No allocation, host effect, capture, suspension or mutable
  shared-local capability is widened. Their internal scalar arithmetic is emitted
  code or the shared ComponentJobOperations kernel, never a private C++ evaluator.
- Machine bodies already reject nested CALL_DIRECT before entry. Remove the
  unreachable NativeMachineContext nested manual interpreter callback; preserve an
  explicit Handoff helper in the machine ABI for unsupported calls.
- Direct synchronous non-machine cases use existing enter_call_impl then
  CallActivation. Indirect calls use their selected immutable site/closure and
  existing capture admission. Async fused activation paths stay unchanged.
- Pending call and parent cursor stay on the exact call until finish_call commits
  the result once. Child/root lifetime and collection remain scheduler-owned.
- No new frame representation, runtime, queue, worker, policy, adapter or artifact
  schema. Publication and retirement synchronization are unchanged. OOM/failure
  still follows the existing shared admission/settlement contract.
- The existing borrowed machine attempt can decline after pure local work; this
  change does not establish fully resumable borrowed activations or a complete
  tier budget/failure matrix. Keep that limitation explicit. No semantic effects
  are admitted on that speculative path.

## Migration and acceptance

Extend the maintained product-owner guard to reject these retired evaluator
symbols in production component headers. Preserve its pre-change failure before
editing runtime. It is an architecture ownership gate, not behavior equivalence.
Existing product semantic tests cover scalar/global commits, lazy direct and
indirect sites, host Unsupported, borrowed effects, closure captures, GC/capacity,
quantum1, generation retirement, OOM and terminal settlement. Preserve them.
Run guarded Fast/Safe prelude/product/database/GC/scheduler/profile suites and fresh
import78, initializer30, authority10, first-invocation promotion6, ordinary240,
separate diagnostic240 and computation9/42. Require no retired evaluator completions
in current service profiles and actual native/JIT/trace/AOT work where asserted by
the maintained gates. Preserve failed runs and exact producer/source/package IDs.
No Node comparisons before complete replacement correctness. Fixed G8/R4/I4/C12/P6
populations remain unchanged; removed evaluators are not accepted final conditions.

Backend/automation benefit is a shared semantic implementation and durable frames
for general calls. Agent benefit is one checked interpreter to inspect and repair.
Placement is core call admission, plus the existing retirement guard. Expected
maintenance complexity decreases. Extra managed-call traffic may cost time; actual
performance and any speedup remain unknown pending equivalent acceptance.

## Qualification exposed callee-feedback and attribution gap

The first removal producer1d321460da74949215d292ee4de0672df744dfb062d12df05761cf7a8cf59603
passes Fast/Safe but fails helper-aot in the unchanged six-case promotion gate.
The actual borrowed machine path now completes the helper without entering a
rooted frame. It neither reports callee hot feedback nor attributes target work;
rooted-only target counters remain0 and target trace never publishes. Preserve
promotion/ and first-* records. This is not repaired by counting publication,
claiming rooted execution for a borrowed activation, or forcing a managed route.

Before correction: use the same tier-owner eligibility/hotness methods for machine
calls. Ordinary borrowed admission requires native_for_progress(target); cold
callees first enter the normal checked frame and feed it. AOT remains cold-ready.
Choose already-published target JIT, optimized AOT or baseline from that owner,
schedule optional JIT/trace under existing quotas and pin its catalog. Completed
borrowed invocations contribute one real entry sample after successful publication;
all consumed native budget contributes real target work, including declined pure
attempts. A declined attempt does not add a second semantic-entry sample before
its managed fallback. Existing speculative borrowed budget/resume limitations are
still not accepted as complete tier correctness.

Diagnostic schema v5 separately records borrowedTierAttempts and
borrowedTierInstructions per physical function. Parent rooted native budget can
include borrowed work: borrowed counters are an overlapping attribution view,
never added to global native totals or described as rooted work. The machine
trace callback attributes actually completed trace instructions to its target.
No performance numbers come from these counters. Verifiers require current v5,
strict integer arrays, entry/work consistency, same physical target and actual
JIT/trace execution; malformed/other-function/publication-only data still reject.
Update cost-profile serialization tests and add negative/borrowed oracle cases.
Rebuild and repeat applicable acceptance on the final producer; first-* and failed
promotion evidence remain historical. No instruction evaluator is restored.


The feedback generation passes product/database/profile checks but the native GC
fixture fails its Return assertion. The fixture primes exactly8 samples, which
is not native_for_progress eligible (it needs count>8); the old borrowed route
ignored that callee threshold. It now enters a legitimate managed child and returns
Continue, which this direct frame fixture does not consume. Prime9 samples and
assert the exact eight cold/one eligible results. This remains far below JIT64 and
retains actual native-root checks; no CLI warmup or threshold change is introduced.
Retain feedback-fast.* and its producer; rerun both configurations.

Borrowed diagnostic counters overlap completed rooted budget. On a declined pure
speculative attempt, the existing parent budget restoration can omit that work;
therefore they are not guaranteed to be wholly contained in charged rooted totals.
Schema5 declares overlap and keeps the views separate. It does not establish exact
exclusive instruction totals or close that existing budget/resumability gap. A
separate owning-boundary correction and quantum tests are still required.

## Qualification update

Implemented and verified in the declared scope. The
[current audit](../plan/vj-final-goal-audit-2026-10-18-native-calls.md) binds final
producer6593a2146aa73c53cc501ee95e51ab623ea2778cfbcd795f9d00721d1b415afe,
fresh Fast/Safe, actual borrowed JIT/trace, representative service evidence and
remaining tier/fallback/budget gaps. Failed intermediate generations are retained.
No numeric performance or complete final-goal acceptance is claimed.
