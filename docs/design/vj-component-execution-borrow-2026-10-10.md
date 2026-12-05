# Canonical Frame Execution Borrow

Status: implemented in the ordinary component activation; targeted correctness
and paired telemetry gates passed. Whole-language performance acceptance remains open.

Source inspection of the largest remaining telemetry function owners finds a
common execution cost: every scalar producer stages and traverses its type through
the public publication protocol, and every local move uses parallel transfer and
clears the whole destination bitmap. Admission already fixes function layouts and
instruction types. These mechanisms are needed at different boundaries, but are
repeated within one serialized, noncollecting activation advance.

Introduce one private physical execution borrow over the canonical frame during
`ComponentActivation::advance`. Its exact registered token and owner thread are
checked once. The frame stays busy until lexical retirement on success, boundary,
yield, failure or exception. Public reads, writes, transfer and root enumeration
cannot reenter an active borrow. No source callback, scheduling, heap allocation
or collection occurs inside it. Function-reference validation remains the trusted
noncollecting authority callback; it cannot reenter the frame.

The borrow reads initialized ranges, publishes admitted one-word scalar producers
with the existing Bool payload rule, copies a local/inline value without staging
unrelated values, and stages parallel phi transfers before committing them. Generic
foreign/public publication retains full shape/reference traversal. Function literal
publication retains exact reference-authority validation. Dynamic initialization,
shape, shared-cell and index rejection are preserved. Canonical storage, value IDs,
multiword/zero-width representation, instruction budget, cursor and root maps do
not gain a second representation or a benchmark selector.

[Sparkplug's common frame design](https://v8.dev/blog/sparkplug) avoids translating
storage between interpretation and baseline code. The applicable mechanism here
is a physical borrow over the same frame and semantic boundary. This candidate
establishes that execution contract and tests the cost of removing redundant
internal publication/transfer work. It is not native compilation or a prediction
that dispatch overhead disappears.

Required correctness gates include scalar limits and Bool rejection, multiword
locals/calls, simultaneous phi loops, wrong/uninitialized/shared-cell transfers,
function authority rejection, attempted read/write/collection reentry, exception
retirement, and GC immediately after an execution boundary. Validate ordinary
source/artifact execution and the unchanged real telemetry contract; use three
paired uninstrumented rounds and independent response/resource replay. Startup,
CPU, throughput, p95 and RSS all remain separate metrics.

Expected effect is lower repeated execution/publication/transfer CPU. Dynamic
instruction decoding, managed calls and allocating builtins remain. A modest
gain cannot explain the complete Node gap or replace the baseline-compiler
comparison. This core change benefits backend/automation execution and gives
agents one inspectable frame lease. Complexity cost is a private lexical capability
and distinct simultaneous-transfer operation; the ordinary activation's repeated
public publication/local-transfer route is removed.

## Verified product comparison

Nine normal and nine ASan/UBSan targets passed. Fifteen ordinary source/build/
artifact checks and expected invalid uncalled-body rejection passed. Three
15-second rounds per source/artifact/Node lane at concurrency 16 used the unchanged
real telemetry application and 32-event response contract; all responses and
resource derivations were independently replayed before sealing.

Source CPU per valid response fell from 0.458165 to 0.409707 ms (10.58%),
throughput rose from 2172.330 to 2428.640 responses/s (11.80%), and p95 fell from
8.037 to 7.134 ms (11.23%). Source CPU still exceeds this paired Node generation
by 14.19×; artifact CPU is 14.33× Node. This validates one contributing design
defect. It does not explain the complete remaining execution gap. Source startup
median did not improve; filesystem coldness and independent listen readiness
remain unknown. Node throughput remains a client-bound observed lower bound.

See the [quantified comparison](../plan/evidence/component-execution-borrow-performance-stage-1791583750075224000/derived-comparison.json) (unavailable)
and [scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md)
for absolute values, ranges, gate disposition and next architecture investigation.
