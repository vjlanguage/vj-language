# C++ Request-Cost Attribution

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This October 2026 Instruments profile and five-strategy execution census are
historical diagnostics. The evidence archive is unavailable in this checkout;
the old execution function names are absent from current C++ source. The
scoreboard retains the summary and interpretation limits in its
[request-cost checkpoint](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).

The profile did not establish per-response CPU attribution or a causal
language-performance gap. Its sampled host-dispatch leaf was 0.69% of native
CPU, so a dispatcher-only rewrite was unsupported as the principal remedy.
Counts and category shares do not establish a current optimization target.
