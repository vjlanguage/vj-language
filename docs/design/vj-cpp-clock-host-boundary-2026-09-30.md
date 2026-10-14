# C++ clock host boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: synchronous clock reads are implemented. All strategies share one checked host owner.
Unix seconds and milliseconds use system_clock; monotonic milliseconds use
steady_clock with an unspecified origin. Results are signed Int64 values in the
normal host ABI. Wall time can move backwards; monotonic time cannot be substituted
for protocol timestamps. No clocks are cached, no process-global mutable timer
state is introduced, and no source side effects occur during contract publication.

The compiler publishes four intrinsic signatures, including sleep(int)->Task<void>.
Clock sleep requires a real external Task and owner-thread timer completion. It
must not block the HTTP execution owner or return an already-settled fake Task.
The first implementation qualifies actual clock reads only; sleep remains an
explicit runtime failure until timer ownership, cancellation, event-loop wakeup,
and all strategy scheduler support are integrated. Full application performance
is Unknown until equivalent workloads complete through the ordinary command.

## Qualification checkpoint

All five freshly built CMake clock component tests pass. They validate tagged
Int64 reads, monotonic ordering for steady_clock only, invalid host identities,
wrong result types, unexpected arguments, and unchanged results on rejection.
Read-only review caught wall-clock ordering assumptions in the initial tests;
the corrected tests remove those assumptions rather than constrain system time.
[Component evidence](../plan/evidence/cpp-clock-host-2026-09-30.json) preserves
initial build outputs and corrected qualification. No per-strategy application
performance is inferred from these shared component checks.

B's ordinary run of cppClockSource.vj performs real Unix and monotonic reads and
returns 42. An unused async function with a string sleep argument fails static
checking. A private clock host call in an unused function is rejected before IR.
An actual sleep call reaches execution and fails explicitly; no delayed Task
support is claimed. The full VJBlog graph now stops at missing intrinsic.json.
[Source evidence](../plan/evidence/cpp-clock-source-2026-09-30.json) records the
commands, binary identity, outputs, and corrected source hashes. Frontend tests
also pass. No Rust or Cargo files were edited or built.
