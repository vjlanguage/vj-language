# Capture one observed computation contract across runtimes

The raw replay repair rejects summary-only paired data. Replace the missing
writer with one request/action driver for both runtimes. Preserve source,
checked-program and AOT VJ tier verification; Node has no VJ tier-publication
requirement. The application work, requests, bodies, independent health check,
client reset, signal, listener-refusal proof and retirement rules are shared.
No Node performance comparison is authorized by this tooling change.

## Confirmed application mismatches

The Node fixture used Number accumulation, which cannot represent the full
permitted integer sum exactly. It also accepted integral floating/exponent JSON
spellings that VJ's JsonValue::Integer match rejects. Use exact integer token
admission, keep the same iterative work and use BigInt accumulation/decimal JSON
output. Do not replace the loop with a closed-form computation.

Its250ms forced exit could close active work before an observed client reset or
valid drain completion. Stop admission with server.close and allow actual active
work/abort cleanup and output flushing to retire naturally. The controller owns
timeouts and must record forced retirement as failure. Official references:
[Node HTTP shutdown](https://nodejs.org/api/http.html#serverclosecallback) and
[Node timing origin](https://nodejs.org/api/perf_hooks.html#performancetimeorigin).
Use an epoch microsecond observation with declared runtime identity; do not
manufacture event ordering from scenario names or sleep durations.

## Boundaries and acceptance

The driver owns only acquisition. Shared Process sanitizes environments, captures
commands/output, and retires child groups. Node stdout retains its original mixed
trace/work/startup lines; the retained JSONL is a strict projection of complete
original JSON records. The read-only raw oracle verifies the projection. VJ keeps
its own original trace/cost witnesses and existing publication checks.

Use a single Linux target, isolated official Node distribution, exact executable
and fixture hashes and a fixed package/source manifest. Reject ISA mismatch before
launch. Freeze source inputs across capture and retain failures. New dependencies
use the existing target checker-tools root, not another build/cache tree. The
declared storage quota includes compressed and expanded dependency bytes.

Reuse the authenticated core service input archive through its exact manifest,
source inventory and cohort binding. Copy only bounded current checker/fixture
source overlays and byte-verify them. Do not recompress or copy the unchanged
producer/source tree per acquisition. Replay authenticates the referenced core
and the complete overlay population; missing/stale archives remain failures.
The Node transport also enforces the same1MiB body bound before handler admission,
returning the owning transport's413 plain body/length/close contract on overflow.

First test parser/serializer/cancellation and graceful drain at the Node application
boundary. Test cursor projection, malformed/partial records and the shared driver.
Then verify all VJ scenarios with the same driver and strict replay before any
paired acquisition. Requalify current prerequisites after verifier changes. Actual
paired correctness, all performance values and overall completion remain separate.
