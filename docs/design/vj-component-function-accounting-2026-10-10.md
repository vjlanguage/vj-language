# Coalesced Function CPU Accounting

Status: implemented, reviewed and validated diagnostic; no diagnostic performance score.

The dense diagnostic performs tens of millions of thread-clock reads. Its raw
phase percentages cannot select the largest remaining CPU owner. Replace that
measurement design before modifying the next production execution mechanism.

The serialized kernel attributes CPU to the active source function in each job
turn. Consecutive instruction boundaries in the same function share one interval.
A function switch closes the prior interval and begins the next; turn retirement
closes the last interval before another job or native wait. Recursive invocations
of the same function coalesce because this is aggregate function attribution, not
an invocation trace. Suspended time and another job's work cannot enter a retained
interval. Names and counters are admitted before effects; intervals retain IDs,
not frame or heap pointers. Error exits close the interval through lexical RAII.

High-frequency scalar, aggregate, String Host, call and return scopes count work
without reading clocks. Only dispatch, JSON, collection, other Hosts and external
HTTP conversion keep coarse phase timing. Function time includes the execution
machinery and nested coarse phases during that function interval. Function and
phase totals are overlapping views and must never be added together. Untimed
phase CPU is null, not zero. A versioned report describes this distinction.

[Go's CPU profiler](https://go.dev/src/runtime/cpuprof.go) uses bounded sampling
rather than timing every instruction. That mechanism controls observation cost,
but does not directly identify VJ's source-function ownership in the existing
native acquisition. Native stack acquisition previously timed out. Coalescing
the serialized VM's function intervals is a smaller synchronous mechanism with
exact scheduling boundaries. It is not a native stack profile and still perturbs
execution; its overhead must be tested against an uninstrumented acquisition of
the same binary and real workload. No corrected or estimated performance score
is derived from diagnostic timings.

Tests cover repeated same-function selection without clock reads, switching and
return segments, independent owners, zero-function work, disabled behavior,
phase nesting, arbitrary-byte names and failure-safe metadata admission. Acquire
all real telemetry response contracts and timed response records through the
ordinary source path; disclose diagnostic exclusion and process retirement.

This diagnostic supports backend/automation performance decisions and gives
agents bounded, replayable ownership evidence. It adds no language feature,
standard-library API, alternate execution path, or benchmark dispatch. Complexity
is one lexical job-turn capability and bounded segment counters. The superseded
dense timing implementation is removed.

## Validation and acquisition

A live count-only scope is counted separately from timed nesting, so close and
metadata binding cannot race its retirement. Two metadata vector allocation
failures leave admission unpublished and reusable. Repeated same-function selection
and 1,024 scalar scopes read no additional clock; deterministic switching, independent
owners, arbitrary-byte names and count-only close rejection pass.

The first coalesced acquisition still times generic Host boundaries as Dispatch
and perturbs CPU by 38–39%. A dedicated count-only Boundary category removes that
hidden dense timer. The corrected acquisition reads 2,842,984 / 2,807,738 clocks,
with 11.8–12.8% same-binary CPU perturbation. Post-String acquisition remains within
10.0–11.8% perturbation. All are diagnostics, never corrected performance scores.

The collector now accepts an explicit diagnostic flag before saving the lane record.
It ensures exclusion metadata survives compression. Earlier diagnostic records have
an outer exclusion disposition; their saved lane flag was derived only from native
sampling and must not be used alone to authorize scoring. Original bytes are retained.
