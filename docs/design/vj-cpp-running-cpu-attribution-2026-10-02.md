# Running-Thread CPU Attribution

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This dated diagnostic sampled Running threads for three October 2026 C++/Node
profiles over a fixed public-read workload. Its exported trace archive is
unavailable in this checkout. The result describes sampled stack shares, not
per-request costs or exclusive causal attribution.

The scoreboard retains the cohort summary: 900,000 ordinary responses and the
coarse owner shares, with category and sampling limits. See the
[running-CPU checkpoint](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
The old dispatcher and program-instance architecture described in the report
is not the current C++ source contract.
