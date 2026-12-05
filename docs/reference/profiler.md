# Introspection and Profiler Metadata

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

The runtime records canonical per-function inclusive samples in `full`
artifacts. VM call frames and native generated frames update the same registry
by canonical `FunctionId`; tail-call reuse closes and reopens logical samples.

Program-facing queries:

```vj
reflect.functionCallCount(functionId)       // uint64-compatible integer
reflect.functionTotalTimeNs(functionId)     // inclusive nanoseconds
```

The debugger C API and optional profiler backend additionally render text, CSV,
JSON, and flamegraph data. Those records retain `function_id` and
`artifact_identity` alongside display names. Minimal and standard artifacts
return zero from the program-facing counter queries; they do not collect
profile data accidentally.

Counters are observational only: they do not expose addresses, stack memory,
source text, or executable code. The canonical mutex protects updates and
snapshots across native threads.
