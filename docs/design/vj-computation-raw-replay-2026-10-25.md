# Authenticate observed cross-runtime computation behavior

## Confirmed defect and boundary

The old paired computation checker reacquired VJ into a temporary directory,
deleted its raw witnesses, and constructed terminal summaries from scenario
names. Its Node contract fixture also supplied fixed terminal lists after sleeps.
That cannot establish observed cancellation, shutdown, or request equivalence.

Replace the summary consumer with a read-only checker of authenticated raw
cohorts. The full gate must call that same checker, rather than a weaker summary
predicate. No runtime, compiler tier, ownership rule, scheduler or host effect is
changed. Placement stays in product verification tooling. Backend and automation
developers gain reproducible failure attribution; agents can repair a missing
acquisition without confusing it with a successful runtime comparison.

## Data and invariants

The manifest binds the exact VJ producer, Linux target, current source and complete
cohort bytes through `EvidenceSet`. The paired payload retains all nine
source/program/AOT by cancel/drainAbort/drainComplete pairs. Each runtime has
`observation.json`, `command.json`, `exit.json`, `trace.jsonl`, stdout, stderr and
the original HTTP records. VJ additionally retains its existing tier/cost evidence.

`runtime-inputs.json` identifies VJ, Node and the actual Node server fixture.
`identities.json` owns their hashes. Require matching Linux ELF64 instruction sets;
one target never qualifies another. Raw program and command identities must agree.

Parse every trace line strictly. Reject malformed JSON, duplicate fields,
nonfinite numbers, invalid request IDs, wrong process IDs, missing timestamps,
duplicate admission, missing/conflicting terminals and reversed abort ordering.
Retain actual numeric IDs and normalize only to explicit protocol roles after
checking the complete expected admission population and the pending witness.
Role normalization permits independent process-local numeric identities.

Revalidate finite, invalid, health and drained responses from exact raw bytes,
status, input, headers and strict JSON. Require the unchanged workload limits,
work-start/work-finish effects, cancellation action and shutdown ordering. VJ's
existing raw observation replay still proves actual target tier execution.
Compute comparison fields from these observations; a declared pass or fixed
terminal vocabulary cannot substitute for them. Recheck all dependencies before
publishing. Verification performs no writes to input cohorts and launches no Node.

## Migration and failure modes

Retire the old tempfile/summary acquisition and standalone sleep-based Node
contract owner. No compatibility mode accepts its output. Keep the real Node
server as the application fixture. A future common acquisition driver must retain
its observed lifecycle data before this checker can pass. Node's `server.close`
preserves active work while stopping admission; forced close and a client reset
are different events and must not be conflated. See the official
[HTTP shutdown contract](https://nodejs.org/api/http.html#serverclosecallback).
This reference is a pending acquisition requirement, not implemented acceptance.

Missing raw records, stale inputs, target mismatch or unqualified acquisition
remain failures. Do not synthesize placeholders or infer performance. Synthetic
unit fixtures exercise rejection paths and never qualify a VJ/Node comparison.

## Acceptance

Use failing tests for summary-only input, malformed traces, foreign process/IDs,
conflicting or missing terminals, incorrect inputs/responses/headers, mutation
and wrong ISA. Positive synthetic pairs must derive actual canonical events and
response equality. Prove the full gate delegates to this owner. Revalidate the
retained current VJ observation separately; no new Node comparison runs in this
change. Full paired acquisition, performance and overall progress remain unknown.
