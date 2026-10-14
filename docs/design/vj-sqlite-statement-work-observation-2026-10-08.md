# SQLite statement work observation

## Evidence and decision

The accepted f266 source-read diagnostic executes 120,008 queries with only nine external preparations per process. Step accounts for 86–87% of query worker CPU. Samples show internal recompilation in both runtimes. External prepare counts cannot distinguish internal compilation from execution.

Add diagnostic-only aggregate SQLite statement counters to the existing connection cost owner. This observes normal product statements and introduces no alternative execution path. It supports backend performance diagnosis and machine-verifiable attribution; it belongs to internal diagnostics, not language core or public standard library.

## Contract

- Observation is enabled only by the existing cost-profile environment variable.
- The connection mutex owns statement execution and counter collection.
- Sample RUN, REPREPARE, FULLSCAN_STEP, SORT and VM_STEP before the lease resets or finalizes its statement.
- Reset each diagnostic counter after collection, so a retained statement contributes each execution once.
- Failed binding and partial executions are retained; counters describe actual work, not successful requests.
- Fixed counters allocate no storage and emit once per completed connection lifetime.
- Counter overflow or negative native counters invalidates acquisition explicitly.
- Preserve existing phase schema and append a separately named statementWork object. Old phase consumers continue to read their declared fields.
- Ordinary uninstrumented execution performs no additional SQLite status calls.

## Acceptance

Run the existing statement-owner and profile gates, extend profile checks for the counter shape and exact RUN counts in deterministic fixtures, and compare the ordinary product's correctness gates after rebuilding. Real application diagnostics must authenticate connection lifecycles and actual response correctness. These counters alone cannot establish CPU improvement or cross-runtime parity.

## Native counter limits

SQLite documents VM_STEP as undefined above INT_MAX operations between status samples. Negative values invalidate diagnostics; arbitrary positive native overflow cannot be ruled out by aggregation. Representative bounded acquisitions must disclose this limit. These are work counters, not a replacement for CPU measurements.

## Component checkpoint

The four SQLite connection, statement owner, profile and database service gates pass under the existing ASan/UBSan build. C++ and Python reviewers report no actionable findings. Ordinary product rebuilding and real application acquisition remain pending.
