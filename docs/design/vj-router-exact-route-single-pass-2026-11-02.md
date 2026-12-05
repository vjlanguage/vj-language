# Router exactness during route construction

Status: candidate; not yet qualified.

The ARM64 candidate passed 414 service responses under GC stress and 30 route
boundary checks across source, program and AOT. In one diagnostic Express run,
source checked work fell from 965 to 793 instructions; the producer binary was
unchanged and the standard-library package identity changed. Four paired blocks
of short ordinary HTTP runs gave first-response ratio 0.975 with descriptive
95% interval [0.948, 1.012], which is inconclusive. [Evidence](../plan/evidence/aarch64-linux-router-single-pass-20261102-local/summary.json) (unavailable).
The full correctness gate, full x86 qualification, source-cold and Node
ratios remain open; these results are not performance acceptance.

The same router source also passed Linux x86_64 source/program/AOT service
checks (414 validated responses with GC stress) and 30 route boundary checks in
the isolated emulated target. The x86 producer remained `b160be55…` and the
target-specific standard-library artifact was rebuilt. [Evidence](../plan/evidence/x86-linux-router-single-pass-20261102-local/summary.json) (unavailable).
This is scoped target correctness, not complete release qualification.

An independent Blog source comparison used four ABBA/BAAB blocks, 16 rounds
per version and 65,536 validated responses. First-valid response was 129.821
versus 130.987 ms (candidate/control 1.009, descriptive 95% interval
[0.981, 1.057]); p95 was 3.271 versus 3.204 ms (0.980, [0.957, 1.014]).
The intervals include no change; no Blog performance improvement is claimed.
[Measurements](../plan/evidence/aarch64-linux-router-blog-abba-20261102-local/summary.json) (unavailable).
The test ran in an ARM64 Docker VM with warm filesystem caches and is not a
source-cold or physical Linux qualification. The complete correctness gate
remains open.

The revised ARM64 standard-library package passed VJ-only Blog, worker,
database-drain, cleanup, host-effect, package-invalidation and worker-trace
checks. [Lifecycle evidence](../plan/evidence/aarch64-linux-router-lifecycle-20261102-r2/summary.json) (unavailable).
Its nine isolated HTTP cancellation/drain scenarios passed behavioral checks,
but source/program did not record target JIT instructions, leaving the required
JIT coverage incomplete. [HTTP evidence](../plan/evidence/aarch64-linux-router-http-lifecycle-20261102-local/summary.json) (unavailable).

The ARM64 source Express correctness profile records 148 checked instructions
in `routeIsExact`, which scans segments already traversed by `compileRoute`.
The current `parameterSegmentIndices` array receives exactly one entry for
each segment whose text starts with `:`. Therefore its emptiness is equivalent
to the existing `routeIsExact` result, including empty segments and a bare
colon. Compute exactness from that array and remove the second scan.

This changes only route-registration work in the standard library. The
registration order, method/path indexes, parameter names, decoded values,
malformed-segment errors, request handlers, task/GC ownership, host-effect
boundaries, checked fallback and tiering remain unchanged. Both branches use the
same `startsWith` test; allocation or decoding failures keep their current
owners. There is no new cache, runtime selector, or process-wide mutable state.

The design follows the general principle of reusing already constructed
representation instead of repeating discovery; V8's [Sparkplug](https://v8.dev/blog/sparkplug)
similarly uses established bytecode and interpreter state to limit compilation
work. That source does not establish a performance result for VJ.

Acceptance requires an ordinary source/program/AOT route contract with exact,
parameterized, overlapping, empty and malformed patterns and escapes; GC,
shutdown and response parity remain required. Measure the same source Express
workload with the candidate standard-library generation against its current
baseline. Keep the checked-artifact and source lanes distinct; a single
instrumented instruction count is diagnostic, not a performance result. The
candidate remains unaccepted until its current producer and source identities
pass the complete correctness gate.
