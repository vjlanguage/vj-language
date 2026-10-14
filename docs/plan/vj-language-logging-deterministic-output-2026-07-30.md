# VJ Logging Deterministic Test Output and Failure Diagnostics

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-016.5`  
**Status:** Closed for the LT-016 contract wave (examples + deterministic
capture). Public `std.log` implementation remains a later shipping task.

## Deterministic test output

Test capture uses a **canonical line format** with no clocks, thread ids, or
source locations:

```text
level|logger|message|key=value;key=value;
```

Field keys appear in fixed lexicographic order among the keys present.
Secret leaves are already `[REDACTED]` before formatting.

Evidence fixture: `tests/misc/testLoggingDeterministicOutput.vj`  
Stdout golden lines are identical on VM and native.

## Failure diagnostics

When a test observes a cleartext secret that should have been redacted, it
throws a stable string:

```text
logging failure: cleartext secret escaped for field token
```

Evidence fixture: `tests/misc/testLoggingFailureDiagnostics.vj`

## Aggregate closure

```bash
./scripts/checks/language/check_vj_logging_closure.sh
```

Runs 016.1–016.4 contract gates, product examples VM/native, deterministic
stdout parity, failure-diagnostic fixture, and `vjfmt --check` on logging
fixtures.
