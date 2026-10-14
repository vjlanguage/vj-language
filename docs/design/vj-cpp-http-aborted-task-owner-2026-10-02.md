# Aborted HTTP Request Task Ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-10-02. Status: implemented and focused-test verified; product shutdown incomplete.

Previously `HttpRequestDispatch::abort` erased the request entry even though the handler retained hot execution semantics. The dispatch owner could no longer count that accepted work or publish its explicit request Task root. Socket disappearance must not imply retirement of accepted application work.

Abort now detaches delivery by marking the entry and keeps its Task in `retained_roots` and `pending_count`. Repeated abort notifications are inert; the request identity cannot be reused until retirement. Drain follows the existing single nested Task layer. A successful terminal aborted result retires without decoding or sending a response; terminal failure still propagates. Existing send-callback reentrancy handling remains in effect.

Debug and ASan/UBSan builds and HTTP request-value test executables exited 0. The added checks verify retained pending count, duplicate identity rejection, retained roots during actual GC, and retirement without sending after execution. Scoped review approved the ownership change. Dedicated nested-task and failed-task abort cases remain additional coverage; full lifecycle correctness is not inferred from this test.

[Source identities and checks](../plan/evidence/cpp-http-aborted-task-owner-2026-10-02.json).

Next integration must require both transport output drain and dispatch pending count zero before completing the serve Task. Owner-thread pumps must continue after client abort and external I/O settlement. Process signals and source continuation through database close remain unimplemented. No performance improvement or five-strategy acceptance is claimed for this revision. Rust and Cargo were not modified.
