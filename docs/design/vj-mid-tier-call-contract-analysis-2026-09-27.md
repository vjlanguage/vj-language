# Mid-Tier Typed Call-Result Analysis

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Hypothesis and disposition

Source inspection suggested that later typed call-result specialization
passes may rebuild a callee graph despite an existing contract on the call
node. The proposed change reused that graph-owned proof during the same build.
The implementation passed the ReleaseFast build and VM suite, but repeated
ordinary-path measurements did not establish a material benefit, and the
follow-up profile showed no reduction in the relevant sampled stacks. The code
change was removed. After rebuilding ReleaseFast from the restored source, a new
five-pair warm-image run measured CPU ratio 2.620x, throughput 23.6% of Node,
and p95 ratio 3.710x. This is consistent with the earlier observations and
does not rescue the rejected hypothesis. The trial remains a rejected
optimization hypothesis, not an accepted compiler invariant or implementation
decision.

## Evidence

The ordinary default `vj run vjblog/api.vj` path was profiled with macOS
Instruments Time Profiler during a response-validated 20,000-request
`GET /api/metadata` workload at concurrency 16. The launcher selected the
linked image and all bodies and headers validated. Profiling timings are
excluded from performance scores.

The VJ process accumulated 3,455 one-millisecond CPU samples over its 2.22 s
active interval. One background mid-tier worker accumulated 1,024 samples;
997 sampled stacks passed through `mid_tier_compile_one`, and 970 contained
`GraphBuilder`. Of those worker samples, 762 included
`infer_typed_call_result_contract` and 777 included
`specialize_typed_call_result_field_loads`. These inclusive stack counts
overlap and are attribution evidence, not exclusive per-function timings.
The main thread accumulated 2,120 samples. The matched benchmark report and
sanitized profile summary are retained beside this document under
`docs/research/evidence/vjblog-current-performance-2026-09-27/`.

Source inspection shows that `GraphBuilder::build()` runs
`specialize_typed_call_result_field_loads()` before and after branched typed
result fusion. The first pass stores a successful result in
`typed_result_type_id` and `typed_result_field_count`. The later pass ignores
those fields for direct and known-target calls, reruns inference, and builds
another complete child `GraphBuilder`. Child builds run the same specialization
pipeline, so this repeated work nests through the bounded inlining depth.

## Cross-Language Mechanisms

V8's Maglev design uses a compact SSA control-flow graph and a deliberately
small pass set to keep optimizing compilation substantially cheaper than its
peak optimizer. The V8 engineering report also measures background CPU as a
resource cost, independently of foreground latency. LLVM's New Pass Manager
stores analyses against a specific IR unit and reuses them while valid; IR
transforms state which analyses remain valid or must be invalidated.

The transferable rule for VJ is that a derived compiler fact has one owner,
an explicit validity scope, and a defined invalidation boundary. Here the
existing call-node contract is owned by the current immutable graph build and
its feedback snapshot, so re-reading it within that build is valid. A new graph
build starts without that proof and still performs normal inference.

References:

- [V8: Maglev, V8's Fastest Optimizing JIT](https://v8.dev/blog/maglev)
- [LLVM: Using the New Pass Manager](https://llvm.org/docs/NewPassManager.html)
- [Go: Diagnostics](https://go.dev/doc/diagnostics)

## Correctness Boundaries

- Only a call node with both a nonzero type identity and a nonzero field count
  may reuse the stored call-result contract.
- A call node without that complete proof still invokes the existing inference
  routine.
- The post-fusion specialization pass remains in place. Newly introduced call
  nodes without a proof still receive the existing analysis.
- Guard placement, field-load representation, deoptimization state, emitted
  code, and runtime semantics remain governed by the existing proof and
  validation paths.
- No feedback or graph fact is read after its owning graph build ends.

## Trial Evidence

Two repeated five-pair, response-validated ordinary default-path metadata runs
used 20,000 requests per process at concurrency 16, warm linked images for VJ,
the Node worker-thread control, and graceful shutdown. The paired CPU ratios
were 2.625x and 2.691x after the change, compared with 2.701x before it. VJ
throughput remained 23.6% and 23.8% of Node. Paired p95 ratios worsened to
3.73x and 3.81x from 3.64x. These observations do not support retaining the
change.

The warm follow-up profile sampled 812 stacks through typed-field
specialization and 792 through typed-call inference, compared with 777 and 762
before the trial. Inclusive samples are noisy attribution, not exact call
counts, but they provide no evidence that the targeted work fell. Raw trial reports and the restored-source benchmark are retained under
`docs/research/evidence/vjblog-current-performance-2026-09-27/raw/diagnostic-profiles/`
with names beginning `vj-route-metadata-after-contract-reuse-`. The initial
profile is diagnostic only; no benchmark lane or prepared-only result is used
to claim improvement.
