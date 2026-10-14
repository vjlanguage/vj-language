# C++ Process Resource Measurement Boundary

Status: implemented and qualified with 35 passed observer/contract/statistics checks, 155 ordinary-source gates, twelve million valid application responses and independent replay. The initial first-health snapshot remains predicate-only; full first-response acceptance requires the separately selected correction. This replaces a measurement gap; it is not a runtime performance improvement. The current five C++ products remain unchanged. Rust/Cargo inputs must not change.

## Need and placement

The current HTTP harness reads rounded `ps` CPU time and samples RSS only after load. These do not prove startup CPU consumption or peak RSS. Resource observation belongs to benchmark tooling, not the language core, runtime, standard library or workload. It helps backend performance diagnosis and makes evidence units, identity and failure modes easier to inspect and replay. Complexity is one platform-specific read-only C++ query tool and a strict JavaScript decoder; no application-specific mechanism is selected.

## Interface and ownership

The Darwin query tool receives one positive PID, obtains a task-name port, reads `TASK_ABSOLUTETIME_INFO` and `MACH_TASK_BASIC_INFO`, and releases its port through RAII. It never launches, pauses, changes or signals the target. Its JSON contains integer strings for raw ticks, Mach timebase, process-start identity and byte values. Unsupported platforms, denied access, malformed PID, inconsistent identity or missing fields fail with nonzero exit. JavaScript does not silently substitute rounded `ps` data when the explicit observer is enabled.

Mach absolute-time CPU totals include both live and terminated threads. Convert user and system ticks using the returned timebase; do not assume nanoseconds on Apple Silicon. Basic task info's `resident_size_max` is a kernel-maintained RSS high-water mark, distinct from physical-footprint accounting and a periodically sampled maximum. Process-start identity is checked around the query and must remain identical across harness boundaries. The task handle binds queries to the same task. PID and snapshot begin/end ticks remain visible in the raw report.

## Data flow and boundaries

The harness continues to spawn ordinary `vj run app.vj` or the equivalent Node command directly. Both use the same optional read-only observer. The initial cohort queries after the health readiness predicate (HTTP 200 and top-level status="ok"), after all routes are qualified, at load start and load end. That initial health response does not undergo full fixture header/body qualification; later route qualification cannot establish an earlier response contract. Query work occurs outside sustained-load timing. Existing readiness elapsed times are captured before observation; observer delays between boundaries are disclosed and are not subtracted as an inferred speedup.

For the initial cohort, publish cumulative process CPU through the readiness predicate and through all qualified routes. The legacy field name `cpuThroughFirstValidHealthMs` overstates the former boundary; it must not qualify CPU through a fully fixture-validated first response. Fix the readiness owner after this frozen acquisition ends and acquire fresh startup evidence. They include process bootstrap and readiness control traffic; they are not pure compiler CPU. The query happens shortly after the boundary, so the query bracket and request-to-snapshot lag must be retained. Report kernel peak RSS through load end; it includes startup and load, but excludes any later shutdown spike. Do not claim complete lifetime peak RSS or other-platform parity from this scope.

Preserve current `ps` measurement behavior when the observer is not requested, so prior sealed cohorts remain reproducible. Add explicit metric-source metadata and only add new paired resource summaries when observation is enabled. Qualification requires all snapshots, matching process identity, nondecreasing cumulative CPU and peak RSS, positive valid durations and complete response/path contracts. Never admit partial metrics by falling back or dropping failed pairs.

## Validation and migration

Before acquisition, validate malformed/unsupported/terminated PID behavior, exact tick/byte decoding, arithmetic overflow checks, cross-snapshot identity and monotonicity rejection, and real same-user live-process queries. A process with released memory must retain its earlier RSS high-water mark. Compare CPU units against the process's own `getrusage` or `process.cpuUsage` as an observer qualification, not a language benchmark.

Review the C++ query and JavaScript integration before serialized acquisition. Freeze all benchmark source, observer bytes, existing product inventories and provider/comparator dependencies. Requalify the same ordinary source and response contracts; authenticate inputs before and after every acquired child/cohort. Record each policy's absolute values, spread, matched ratios and intervals. Scores belong to the new observer cohort only. No production rebuild or old-score transfer is implied by tooling changes.

## Official references

Apple's [task implementation](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/kern/task.c) fills absolute CPU times and reads the resident ledger lifetime maximum. Its [resource implementation](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/kern/bsd_kern.c) and [public resource structures](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/sys/resource.h) distinguish current resident size from physical-footprint high-water marks. The installed SDK headers define the exact interface used to build this tool; pin their identities during qualification. Node's [process resource APIs](https://nodejs.org/api/process.html#processresourceusage) describe self-process accounting and provide an independent qualification boundary. These references justify measurement semantics, not a predicted VJ improvement.
