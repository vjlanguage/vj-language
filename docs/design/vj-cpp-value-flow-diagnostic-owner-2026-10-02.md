# Value-flow diagnostic owner

## Contract (written before implementation)

The aggregate primitive replacement removed the generic host measurement boundary. Current allocation attribution must follow the canonical ValueStore used by every execution tier, including synchronous native calls and resumed compiled tasks. This is diagnostic infrastructure, not an ownership optimization or performance improvement.

One single-thread-owned store captures `VJ_CPP_VALUE_FLOW_PROFILE_FILE` once at construction. When absent or empty, no counters, timers or output are enabled. Profiling counts logical heap entries by kind, validated copy attempts by source kind, including allocation failures (immediates are separate; rejected handles have a separate counter), successful copy-on-write backing detachments, and primitive calls/failures plus their allocation-count deltas. These are not malloc calls, deep-copy bytes or CPU time. Primitive allocation deltas include nested ValueStore copies, and cannot be added to the independent total-allocation counters.

Counters saturate explicitly and mark the record invalid for exact attribution after saturation. Internal operations do not suspend, call user code or collect, so operation-local allocation deltas use the same store without concurrent mutation. Failed operations and exceptions retain their allocation effects. Profiling does not change error propagation, copying, rooting or collection policy.

The store implementation owns counters and emits one JSONL record before its destruction completes. Moving the ValueStore transfers that same owner and emits once. Multiple stores within one process serialize record output; simultaneous processes must use distinct paths, with file/write/close failures reported on stderr; an experiment requires complete parseable output and normal application shutdown. No pointers, borrowed values, native resources or source data enter the profile record. The disabled normal path retains the same source semantics with measured disabled-path overhead reported separately.

Acceptance includes exact small-fixture copy/detachment/failure counters, moved and disabled stores, existing value and primitive suites, native sanitizers, read-only C++ review, and ordinary populated application qualification. Instrumented application timing is excluded from performance conclusions. Five-strategy normal-product requalification and timing remain a separate gate after implementation; earlier binary scores cannot establish the source revision's performance.

## Implemented checkpoint

The C++ owner is implemented and read-only reviewed. Three native and three ASan/UBSan component checks pass; five products pass 60 ordinary-source checks, 50,000 instrumented responses and 1,000,000 normal measured responses. The controlled 400,000-response native comparison records disabled-path throughput -0.88%, CPU/response +0.82% and p95 +1.12%; this is a diagnostic cost, not an optimization. See [measured results and limitations](vj-cpp-value-flow-owner-result-2026-10-02.md).
