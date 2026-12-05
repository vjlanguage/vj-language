# C++ Process Resource Metrics: Five Policies

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->

This dated cohort compared five unchanged C++ products against Node on the
populated public-read workload. Its acquisition directory is unavailable in
this checkout, so raw response and resource records cannot be independently
replayed here.

The original readiness and CPU-through-health fields accepted an HTTP status
and JSON predicate, not the complete fixture response contract. Treat those
startup values as predicate-only. The follow-on resource cohort also measured
end-of-load high-water RSS, not complete lifetime peak RSS. Later corrections
and limits are in the
[first-qualified-response owner](vj-cpp-first-response-qualification-decision-2026-10-03.md)
and [measurement-boundary decision](vj-cpp-process-resource-measurement-decision-2026-10-03.md).
The scoreboard retains the dated result summary; see its
[process-resource checkpoint](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md).
