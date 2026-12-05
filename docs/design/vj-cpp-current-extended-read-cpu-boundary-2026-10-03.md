# C++ Extended-Read CPU Boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This dated document records a sampled Running-thread diagnostic over three
ordinary-source products and a fixed 19-route read workload. Its raw profiler
payload is unavailable in this checkout, and its named implementation owners
were not found in the current C++ source tree. Do not use the recorded source
map as a current architecture description or the sampled shares as exclusive
cost attribution.

The performance scoreboard retains the result summary and its limits: sample
shares use different language boundaries, request counts inside the sampling
window are absent, and repeated-window variance was not measured. See the
[extended-read checkpoint](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
