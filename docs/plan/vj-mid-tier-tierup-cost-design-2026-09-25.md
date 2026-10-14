# VJ Mid-Tier Tier-Up Cost and Ownership Redesign

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-09-25
**Status:** Design decision grounded in current-worktree source inspection,
macOS sampling, and equivalent HTTP request benchmarks. No tier-up policy or
compiler implementation change is approved by this document alone.
**Goal:** Reduce real request-time CPU interference and make optimized-tier
compilation predictable without moving work onto startup/first-request paths,
weakening language semantics, or replacing the ordinary `vj run` route.

## Decision summary

The first design target is not “lower the inlining threshold.” New paired
evidence found a more costly control-plane defect: the runtime repeatedly
recompiles the same unsupported async continuation entries. Two traced
10,000-request runs each spent about 2.4-2.5 seconds in rejected continuation
compiles while successful mid-tier compiles totaled only about 2.5-2.6 ms.
Those failures came from only eight unique function/continuation-offset pairs
per run. Current code remembers one specific structural rejection
(`continuation_contains_suspend_boundary`); other failures, including
`unknown`, are eligible for another compile attempt on a later resume.

Fix the compile-attempt state machine first: a failed attempt must carry a
stable typed reason and a fingerprint of every compile-relevant input. A
deterministic unsupported result suppresses an identical retry; a changed
compiler input, module body, continuation frame shape, inline budget, or
relevant feedback invalidates that result; resource failures remain retryable.
This is a versioned negative compilation result, not a time-based backoff or a
permanent per-function “give up” bit. The worker still never controls runtime
correctness: a rejected result keeps executing the existing baseline path.

The second design target is speculative graph construction. The direct source
defect is that VJ builds a complete recursive callee graph before it knows
whether the candidate fits its inline budget. This makes the current budget
primarily an **acceptance limit**, not a reliable **compile-work limit**.
Rejected candidates can already have recursively built descendants, CFGs,
deoptimization frames, and temporary vectors. After eliminating repeat
identical failures, redesign inlining as two distinct stages:

1. **Candidate planning:** use compact immutable summaries and call-site
   feedback to select a bounded set of candidates and estimate marginal cost
   before constructing child graphs.
2. **Selected graph construction:** build only candidates that passed the
   admission plan, with a hard aggregate compile-work budget in addition to
   graph-size and machine-code limits. If facts are missing or a bound is
   reached, retain a normal guarded call; do not alter semantics.

Neither change replaces the independent worker-ownership fix. Attempt keys,
planning, and graph building must consume a transitively immutable compile
snapshot; workers must not dereference live VM objects or publish code. The
owner validates attempt fingerprints and completed products.

## Evidence and limits

### Current measured workload

The retained JSON files in
`docs/research/evidence/vj-mid-tier-tierup-design-2026-09-25/` record five-round
ReleaseFast VJBlog/API comparisons with the same three routes, concurrency 1,
300 requests per round, populated database fixture, response-body validation
on all 300 responses, and HTTP 200 results. The selected default lane was
separately traced as `linked-image` / `warm-cache`.

| Lane | Median ready time | Median throughput | Median p50 / p95 / p99 | Evidence limit |
|---|---:|---:|---:|---|
| VJ ordinary default candidate | 28.597 ms | 3,768.9 req/s | 0.232 / 0.413 / 0.706 ms | Timing rounds themselves mark selection unverified; a separate traced run on the same default setup proves linked-image/warm-cache selection. First round had a ~400 ms anomaly. |
| Node 24.14.1 equivalent | 54.224 ms | 7,799.3 req/s | 0.112 / 0.199 / 0.360 ms | Five rounds, same request/body contract. |
| VJ forced cold source | 278.881 ms | 1,418.0 req/s | 0.494 / 0.673 / 1.068 ms | Explicit source-compiler lane; not the ordinary warm-image path. |

The tested response routes, fixtures and body-validation contract match, but
the Node control registers only the three tested routes while VJ initializes
the full application route graph. This is useful request-path evidence, not a
fully equivalent application-initialization or startup comparison. It
establishes that this ordinary VJ serving configuration remains materially
behind the simpler Node control on the measured request workload, while its
linked-image readiness result is not a clean Node startup comparison. It does
**not** establish the gain of
the diagnostic-gating change causally: the prior and post-change comparisons
were not randomized paired trials. The post-change sample is diagnostic
evidence, not proof that this compiler design alone explains the throughput
gap.

### CPU profile

The before/after `sample` captures are retained beside the benchmark records.
Before diagnostic gating, main-thread stacks repeatedly reached
`getenv` through `diagnostic_require_owner` and live-profile validation during
feedback mutation. Those calls are now compiled out unless
`VJ_ENABLE_RUNTIME_FEEDBACK_DIAGNOSTICS` is defined. This removes that known
instrumentation defect from the ordinary feedback hot path.

After the gate, the worker sample records 1,206 frames in
`mid_tier_worker_loop`, 764 in `mid_tier_compile_one`, and nested
`GraphBuilder::build` / `build_ssa` / `build_block` / `build_call` stacks.
Nested `build_call` repeatedly re-enters child `GraphBuilder::build`; graph
allocation and frame construction also appear in the worker stacks. This is
strong localization of compiler-worker CPU, but sampled stacks alone cannot
attribute end-to-end request loss to one compiler function or establish the
fraction of CPU that would disappear after redesign.

The 30,000-request post-change VJ run validated all response bodies and
reported 5,016 req/s, p50 0.177 ms, p95 0.235 ms, p99 0.295 ms, and about 191%
process CPU. There is no matched 30,000-request pre-change run or Node control;
do not treat this number as an A/B speedup or parity result.

An additional randomized five-pair source-cold A/B was run after writing this
design. Both modes used the same VJBlog source path, populated fixture, three
routes, concurrency 1, 300 requests, body/status checks, and ReleaseFast
binary; only `VJ_VM_MID_TIER` differed. Every response was 200 and every body
was validated. In all five pairs, mid-tier-on throughput was lower and p95
latency was higher than its paired off run. Median throughput was 2,721
req/s off versus 2,552 req/s on (about 6.2% lower on); median p95 was 0.248 ms
off versus 0.318 ms on (about 28% higher on). Median time to first ready
response was 269.77 ms off and 269.53 ms on, so this short run gives no
material startup signal. Raw records are in
`source-mid-tier-ab-300-c1.json`.

This is causal evidence for a **net negative mid-tier effect within this
source-cold service window**. It does not show whether mid-tier eventually
repays its cost on a longer-lived/hot workload. The 300-request trace proved
that async compilations are actually scheduled and published in the on lane.
However, the later 10,000-request trace locates a much larger hidden cost than
successful tiering: each on round contained 2,479-2,586 rejected continuation
compile events, with summed reported compile time of 2,397-2,512 ms; successful
mid-tier code generation totaled only 2.539-2.609 ms. The repeated failures
were concentrated in eight `(function, continuation offset)` keys in each
round. The request benchmark's `baselineTierCompileMs` aggregation counts
successful compilation events only, so it had hidden this cost in its summary.

The 10,000-request on/off medians were 5,500.8 vs 4,888.7 req/s (on 11.1%
lower) and p95 0.2491 vs 0.2761 ms (on 10.9% higher); all five paired rounds
favored off. These runs were source-cold, with startup before the timed request
window. The result is not a steady-state claim about a warmed persistent
process. The two diagnostic trace rounds also use per-dispatch instrumentation
and are not performance data. In each trace round the mid-tier-off lane had no
mid-tier compile events; the on lane had 26-27 successful mid-tier compiles,
19/13 ordinary async failures, and 2,586/2,479 continuation failures.

The continuation compiler initializes its rejection reason to `unknown`.
This investigation labelled several previously silent emitter exits and split
call-argument validation into frame, descriptor, target, and range failures.
A 1,000-request diagnostic then classified the repeated rejection as
`invalid_call_argument_window`: for `schemaHealthStateAsync$asyncBody` at resume
offset 36, a linked-call argument range was one slot beyond the recovery-frame
stack. The compiler inserts a synthetic callee into its graph execution stack,
while the recovery snapshot intentionally omits it. Typed-argument recovery
already translates that coordinate; call guards also need the recovery-frame
coordinate. A centralized `recovery_frame_stack_index` conversion was added at
those guard construction sites.

That coordinate correction is **not yet the full correctness fix**. The next
normal source-lazy run still fails with mid-tier enabled but succeeds with it
disabled. An isolated repeated `markdown.renderBodyHtml` reproduction has the
same tier-dependent failure. The trace proves that
`markdown.vj::moreSeparatorLengthAt` compiled and executed in mid-tier and that
`std.array::at` deoptimized at its throw instruction with
`guard_failure_throw`; the source loop should only pass indices 0 and 1 for its
two-element pattern array. This localizes a mid-tier miscompile or recovery
state error across that call path, but does not yet identify which generated
value first diverges. The benchmark cannot proceed until this correctness
reproduction is fixed on the ordinary tier-enabled path. Do not suppress this
failure with tier-policy changes, eager-only execution, or a Markdown rewrite.
The saved tier trace is
`docs/research/evidence/vj-mid-tier-tierup-design-2026-09-25/migration-mid-tier-enabled-failure.jsonl`.
It records `moreSeparatorLengthAt` publishing a 14,868-byte body from a 118-node,
19-block graph with 8 known calls and 18 call-target guards, followed by
`array.at` deoptimizing at `throw`. This graph expansion is a useful inspection
target, not yet proven to be the first incorrect operation.

The 300- and 10,000-request paired tests prove a negative effect for these
workloads, not its sole cause. The large rejected-compile total strongly
localizes wasted work. Remaining contributing costs may include owner feedback
capture, graph construction before failure, event-loop wakeups, and generated
code execution quality; the post-fix A/B must show which remain.

### Independent cold-start work still open

The five source-cold VJ runs reported median phase times of 0.40 ms parsing,
93.88 ms source-interface preparation (50 modules), 120.12 ms semantic
analysis, 1.00 ms IR generation, and 0.89 ms bytecode generation. The bulk is
before IR/codegen. This shows that further parser/backend tuning would target
small measured terms. It does **not** prove duplicated semantic work or say
which operation inside interface preparation/semantic analysis dominates.
The implementation walks the source dependency closure in
`run_prepare_source_interfaces_before_entry` and then invokes
`semantic_analyze`; nested phase accounting and an equivalent Node application
initialization graph are still required before choosing a frontend redesign.
This cold-source issue is independent from the mid-tier request-time CPU
interference and remains open after the tier-up redesign.

### Direct source root cause

#### Continuation failure is not a memoized compile result

`mid_tier_request_continuation` checks for an in-flight job keyed by function,
resume offset, and stack depth. Once the worker finishes, only failures whose
reason equals `continuation_contains_suspend_boundary` are inserted into
`VjMidTierState::continuation_rejections`. That rejection vector is checked by
function, module identity, and resume offset. A code-generation failure with
any other reason is destroyed after tracing and is therefore eligible for a
fresh feedback clone, graph build, and machine-code attempt at the next
matching suspension. The 10,000-request trace shows this is not hypothetical:
2,479-2,586 rejected compiles per round collapse to eight distinct
function/offset pairs.

The compiler still defaults its rejection reason to `unknown`, so failure
classification is not closed globally. The paths found in this investigation
now return explicit reasons; the top-level emitter also reports an explicit
unclassified-emitter failure if a lower-level path leaves `unknown` behind.
That improves diagnosis but is not grounds for caching a broad reason as
deterministic. Close the remaining reason paths and finish the tier-dependent
correctness reproduction before implementing a rejection ledger.

Required attempt identity: module/artifact generation, function, resume
offset, stack depth, continuation representation mask, tier/compiler ABI,
inline budgets, and a normalized fingerprint of specialization-relevant
feedback. Raw invocation counters must not be hashed directly because they
change on every call and would defeat suppression. The fingerprint should
change when type/shape/call-target/branch facts or a budget tier changes.
Resource failures such as allocation or executable-memory failure remain
retryable. Persist the rejection while this identity remains current; do not
use a timer or fixed retry count as a substitute for input invalidation.

#### Inline graph budget is checked after construction

`GraphBuilder::try_inline_direct_graph` in
`src/vm/mid_tier_compiler.cpp` constructs `VjMidTierGraph child`, creates a
recursive `GraphBuilder`, and calls `builder.build()` before checking
`child.blocks`, `mid_tier_inline_cost(child)`, and the parent's remaining
budget. It also discovers some statically linked targets from calls before
those final admission checks. Consequently:

- the cost bound limits what is spliced into the parent but does not avoid the
  recursive work used to discover that the candidate is too costly;
- descendants can be expanded before the parent candidate is rejected;
- graph-node limits prevent unbounded final graph growth but are later than
  necessary for avoiding abandoned intermediate construction;
- a single worker and a pending-queue bound limit concurrency/queue length,
  not the CPU cost of one admitted compile.

This explains another demonstrated source of compiler-worker cost. It ranks
after repeated failure attempts in the implementation sequence, but still
needs to be corrected: suppressing duplicate failed jobs does not make one
first-attempt recursive graph build cheap. Neither defect alone is the proven
sole cause of the Node throughput gap.

## Cross-language mechanisms and VJ adaptation

- **V8 Maglev** uses a compact SSA/CFG design aimed at fast optimizing
  compilation, and V8 separates fast baseline compilation from expensive
  optimizing tiers. For VJ the useful lesson is to bound the work of the
  optimizing tier and keep ordinary execution independent of whether that work
  finishes. [Maglev design](https://v8.dev/blog/maglev), [Sparkplug and short-lived
  execution](https://v8.dev/blog/sparkplug).
- **V8 dynamic tiering** explicitly notes that background compiler CPU can
  compete with application work and that compiling never-hot functions wastes
  resources. It favors tiering only functions that actually execute
  repeatedly. [Dynamic tiering](https://v8.dev/blog/wasm-dynamic-tiering).
- **V8 speculative inlining** uses call-site feedback and an inlining budget;
  the budget bounds graph growth and compilation/code-size tradeoffs.
  [Speculative inlining](https://v8.dev/blog/wasm-speculative-optimizations).
- **Go's inliner** has explicit call-site cost/admission logic and PGO-aware
  scoring. Its own compiler discussions document why cost modeling must be
  judged against compile time, code size, and generated-code runtime together,
  rather than tuned as an isolated threshold. [Go inline implementation](https://github.com/golang/go/blob/master/src/cmd/compile/internal/inline/inl.go),
  [Go inliner cost-model discussion](https://github.com/golang/go/issues/17566).
- **Rust ownership / Swift Sendable / actor isolation** inform a separate hard
  boundary: only immutable owned compile data crosses to workers; the VM owner
  resolves runtime identities and publishes. Existing VJ ownership audit:
  `docs/plan/vj-mid-tier-compile-snapshot-ownership-design-2026-09-25.md`.

These mechanisms support bounded, evidence-driven tier-up, not copying another
language's thresholds or syntax.

## Target architecture

### A. Immutable per-function compilation summaries

Create or derive a versioned summary from validated bytecode/module images. It
contains only facts useful before graph construction, for example:

- bytecode length and opcode histogram;
- basic-block / branch / loop counts from a linear structural scan;
- whether the body can suspend, use dynamic globals, allocate managed values,
  cross module boundaries, or require complex recovery state;
- declared parameter/result contracts and effect/call summaries;
- direct call edges as stable module/function IDs;
- summary fingerprint tied to module artifact identity and ABI.

The summary is not a replacement for semantic validation or GraphBuilder. It is
a conservative work estimator. Unknown or stale facts reject speculative
inlining but retain the normal call.

### B. Plan candidates before recursive construction

For a hot function, build a candidate plan in deterministic priority order:

1. direct call-site feedback proves which target(s) were observed;
2. the immutable summary proves body shape and conservative upper-bound cost;
3. the plan checks aggregate graph node, recovery-state, compile-work, and
   estimated code-size budgets;
4. only selected candidates are recursively materialized into graph nodes;
5. exact post-build validation confirms actual cost remains within the plan;
   a mismatch rejects that candidate and records estimator error.

The important structural guarantee is: **a candidate rejected by the cheap
plan must not have recursively built its child graph.** Avoid implementing a
parallel "fast inline path". The planner becomes the single admission owner
for all inlining candidates, with direct leaves and cross-module candidates
represented as policies in the same plan.

### C. Bound compiler work, not only output size

Each compile job receives explicit budgets for:

- total summary visits;
- candidate count and inline depth;
- total graph nodes built, including discarded candidates;
- recovery-frame/value slots materialized;
- wall-clock or cooperative work units, with cancellation checks between
  candidate bodies (not arbitrary interruption inside mutation);
- generated code size.

Admission priority must be based on measured execution/call-site heat and the
expected benefit of replacing baseline work, while accounting for compile
cost and expected remaining process lifetime. Request-scoped jobs must not
automatically outrank earlier high-value jobs merely because they were
admitted during a request. Tiering policy should estimate whether saved
baseline execution cost can amortize capture + compile + publication cost;
before that estimate is credible, the conservative behavior is to preserve
baseline execution and keep speculative optimization work within an explicit
CPU/work budget. Do not increase the worker count before measuring contention;
more compiler threads can worsen serving throughput.

### D. Safe worker input and transactional publication

Use the immutable snapshot and owner-publication contract in the existing
ownership design: worker receives only transitive snapshot-owned immutable
bytes/metadata and value feedback; it returns unpublished code, recoveries,
and typed relocations; owner validates generation and dependencies, resolves
IDs, attaches module leases/GC roots, seals W^X memory, and publishes atomically.
Stale products are discarded. Workers never mutate `VjVM`, module tables,
feedback, or callable objects.

This ownership work and bounded candidate planning are separate changes with
separate regression evidence. Do not combine them into one opaque rewrite.

## Implementation sequence and acceptance

1. **Record baseline reproducibly.** Run randomized AB/BA ReleaseFast rounds
   for ordinary `vj run` and Node on the exact same route/middleware/init graph,
   DB fixture, response validation, concurrency and duration. Record artifact
   selection on a separate traced run. Collect request-phase CPU profile with
   compiler worker on and off only as a diagnostic contrast; the off lane is
   not a product performance claim.
2. **Introduce summary/plan types behind tests.** Test summary invalidation,
   conservative rejection, cyclic call graphs, recursion/depth, stale module
   fingerprints, body materialization, and exact post-build budget agreement.
3. **Route all inlining through pre-admission.** Remove recursive speculative
   child construction from pre-admission decisions. No old-path fallback.
4. **Close compile snapshot ownership.** Worker input must be transitively
   immutable and value-only; verify stale result rejection at owner publication
   and module/GC lifetime behavior.
5. **Validate semantics and safety.** Run focused direct/dynamic/cross-module
   calls, deoptimization, async and migration regressions; VM/native parity;
   sanitizer and race checks that are stable on the supported toolchain.
6. **Benchmark the ordinary command.** Repeat randomized equivalent VJ/Node
   request benchmarks with mid-tier enabled by default. Require unchanged
   response bodies and semantics, no errors, and report startup readiness,
   listener readiness, first request, steady-state throughput/latency, CPU,
   RSS, tier compile CPU/time, job count, discarded candidate work, and
   deoptimizations separately.
7. **Judge the whole tradeoff.** Keep the redesign only if it improves ordinary
   request performance or startup/CPU without regressing correctness, code
   quality on sustained workloads, or cold-source startup. Retain all raw
   benchmark/profile artifacts and the exact build/runtime identity.

Do not call the target reached until ordinary `vj run app.vj` cold-source and
validated-artifact startup, plus sustained execution, are repeatedly within
the agreed Node-equivalent range on semantically equivalent workloads. Current
evidence does not meet that bar.

### 2026-09-25 post-poll continuation admission revalidation

The current ReleaseFast binary reproduced a narrower state-machine defect
than the earlier 10,000-request trace: in one traced 1,000-request source-cold
VJBlog run, 25 `healthAsync$asyncBody` continuation compilations completed
with `continuation_budget_not_higher`, summing to 71.680 ms. These candidates
were discarded because a matching or stronger continuation had already been
published. The benchmark validated 1,000/1,000 response bodies and HTTP 200;
the trace also recorded 25 such attempts at the same continuation resume
offset. The old 2,479-2,586 `unknown` failures belong to the earlier compiler
state and must not be presented as the current count.

The admission owner first observed the continuation cache at resume, then
`mid_tier_request_continuation()` polled completed worker jobs before enqueue.
That poll can publish a stronger code entry and make the caller's earlier
tier-up decision stale. Admission previously checked pending/rejected jobs
after polling but did not recheck the published-code cache, so it could spend
CPU compiling a candidate that publication would discard. The current fix
factors the publication-dominance predicate into one helper and uses it both
after owner polling and at publication. Its identity includes resume offset,
stack depth, module identity, representation mask, OSR mode, and inline
budget. This also removes the previous admission/publication disagreement in
which publication ignored the representation mask and OSR mode.

After rebuilding ReleaseFast, the same traced workload again validated
1,000/1,000 response bodies and HTTP 200. It recorded zero
`continuation_mid_tier_rejected` events, eight published continuation entries,
and zero deopts. This proves the redundant-publication rejection disappeared
in this sample. Its one-round throughput/readiness/CPU values are not an A/B
performance claim: the two trace runs were not randomized repetitions and
instrumentation changes timing. The retained reports are
`/tmp/vj-current-tier-diagnostic.json` (before) and
`/tmp/vj-current-tier-postfix.json` (after).

The ordinary ReleaseFast `tests/debug/reproMarkdownTierLoop.vj` source path
also passes with both baseline and mid-tier enabled after the existing
linked-call recovery correction. The ReleaseFast VM suite passed 432/432.
The existing `check_vjblog_continuous_mid_tier_region.sh` ran its trace and
passed the new redundant-compilation assertion, then failed its later
independent requirement that the selected request-handler graph expose a DB
field-read or scalar DB boundary. Keep that gate failure visible; do not
weaken it or call the whole gate green.

### 2026-09-25 current source-cold mid-tier A/B

After the post-poll fix, five alternating ReleaseFast `vj run vjblog/api.vj`
source-cold pairs compared `VJ_VM_MID_TIER=0` and `=1`. Each process used a
fresh populated fixture, the same three read paths, concurrency 1, 1,000
requests, full body/status validation, and required graceful shutdown. All ten
processes selected `source-compiler`, returned 1,000/1,000 HTTP 200 responses,
validated every body, and exited 0 without forced shutdown. No startup or tier
trace was enabled for these timing rounds.

| Mode | Median ready | Median throughput | Median p95 | Median process CPU | Median RSS |
|---|---:|---:|---:|---:|---:|
| Mid-tier off | 296.79 ms | 4,352.5 req/s | 0.239 ms | 190 ms | 202.3 MB |
| Mid-tier on | 297.52 ms | 4,144.4 req/s | 0.277 ms | 390 ms | 216.1 MB |

All five pairs favored mid-tier off for throughput and p95. Median throughput
was 4.8% lower with mid-tier on, median p95 was 16.0% higher, and process CPU
was about twice as high. Median readiness differed by less than 1 ms; one on
sample had a 342.49 ms readiness outlier. This is causal evidence that
background tier-up currently loses for this short-lived source-cold process
window. It does not establish the result for a long-lived server, a validated
startup-image lane, or Node parity. Raw rounds are
`/tmp/vj-tier-ab-valid-{1..5}-{off,on}.json`.

The separate instrumented 1,000-request run reported 221.379 ms of mid-tier
compilation after the fix (before: 232.182 ms); those values are diagnostic,
not a before/after timing claim. The next design task is to identify how much
compile CPU belongs to useful published code versus accepted-but-evicted or
unpublished candidates, then compare whether any saved execution cost repays
that work across a long-lived process window. Do not disable tier-up globally
based on the short-lived result. Repeat the ordinary warmed-image VJ/Node
request comparison with artifact selection verified on separate trace runs;
the Node control's remaining handler/module equivalence limits still apply.
