# C++ Call Target Index Result

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: controlled typed-slot public-read comparison; full goal incomplete.

The candidate replaces `build_call`'s whole-function-chain async lookup with
the existing compilation-owned positive function index. Both binaries use
the same frontend, complete semantic checking, runtime, and ordinary source
command. Only that lookup differs. Rust sources were not changed.

Ten counterbalanced pairs used the fixed 19-path workload, 10,000 validated
requests per process, concurrency 16, and disabled profiler/trace output.
All 200,000 measured responses passed status, body, and header qualification.

| Metric | Linear median | Indexed median | Paired candidate/baseline | 95% interval |
| --- | ---: | ---: | ---: | --- |
| Ready ms | 68.307 | 67.553 | 0.98472 | 0.92621–1.00076 |
| All paths ready ms | 76.164 | 75.078 | 0.98501 | 0.93605–0.99819 |
| Requests/s | 10,541.48 | 10,566.80 | 1.00320 | 0.99882–1.00796 |
| p95 ms | 3.01608 | 3.00660 | 0.99694 | 0.99201–1.00419 |
| CPU ms/response | 0.123 | 0.123 | 0.99593 | 0.99187–1.00000 |
| End RSS bytes | 70,713,344 | 70,705,152 | 0.99988 | 0.99769–1.00197 |

Only the all-path startup interval excludes no change. This is a small
workload-specific gain, not a solution to the overall startup/runtime gap.
No Node comparison was run in this controlled family. Five-strategy current
revision acceptance, warm artifacts, peak memory, graceful shutdown, and full
application parity remain incomplete. The current product build was restored
to indexed source after producing the linear control; immutable snapshots
remain under `zig-out/performance/cpp-call-target-index-2026-10-02`.

[Raw comparison](../plan/evidence/cpp-call-target-index-controlled-comparison-2026-10-02.json),
[binary hashes](../plan/evidence/cpp-call-target-index-binary-identity-2026-10-02.json),
and [reproduction](../plan/evidence/cpp-call-target-index-controlled-reproduction-2026-10-02.py).
