# Program-owned optimizing compilation session

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented for the checked subset. See the [measured result](vj-cpp-tiered-compilation-session-result-2026-10-01.md) for acceptance scope and limits.

## Evidence and mechanism

An ordinary 100,000-response VJBlog diagnostic completed 43 tiered compilation
jobs containing 203 function instances but only 84 canonical functions. The
existing tiered owner creates an independent LLJIT for each subset. Source
inspection confirms that every subset emits every body. Completed compilation
wall time totals 2,252 ms; this is not CPU time or startup attribution.

LLVM ORC separates an ExecutionSession and its JITDylib symbol ownership from
materialization. One program can publish multiple modules into one symbol
namespace: https://llvm.org/docs/ORCv2.html . This fits a checked immutable VJ
program; it does not justify sharing code between unrelated programs.

## Ownership and invariants

- Each product executor owns one session, created lazily by its compilation
  worker. The worker exclusively mutates its canonical function table.
- Native selects fast machine-code generation; tiered selects the existing
  optimizing machine-code generation level. Sharing does not change tier policy.
- Canonical function IDs identify symbols and runtime callable payloads. Local
  subset positions only identify CFG table references and entry wrappers.
- A published function is immutable. Later subsets declare it rather than emit
  its body again. A failed publication poisons further session compilation;
  existing handles remain valid and the typed owner supplies fallback.
- Worker completion publication remains synchronized. Executor destruction joins
  the worker, destroys handles, then releases the session. Compiled handles also
  retain shared LLJIT ownership, so code lifetime never depends on a raw session
  pointer after compilation.
- Standalone tiered programs retain their owned compilation behavior. Ordinary
  product subsets use the program session; no benchmark selector is introduced.

## Acceptance

Check overlapping subsets with different local orders, stable callable results,
managed root publication, execution after session-handle destruction, invalid
policy rejection, and existing tiered behavior with assertions enabled. Run
ordinary fixtures for all five flags. Compare uninstrumented before/after
startup, CPU, throughput, p95, and RSS on the fixed workload; report regressions.
The diagnostic profile alone does not establish a performance gain.
