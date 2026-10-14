# VJ Stage Four — Server VM/Native Observable Comparison

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-029.2`  
**Status:** VM and native compared for exit code and the machine-checkable
`STAGE4_SERVER` observable line defined by `029.1`.

## Compared signals

| Signal | Rule |
|---|---|
| exit code | Both `0` and equal |
| Observable line | Exact match to `STAGE4_SERVER tcpSuccess=OK 201 tcpError=ERR 500 taskOk=201 taskMissing=404 taskError=500 exit=0` |
| Error-path markers | Fixture still contains `ERR 500`, `request failed`, accept-timeout null |

Logs are asserted inside the fixture (redaction), not scraped from stderr.

## Entry point

```text
./scripts/checks/stages/check_vj_stage_four_server_vm_native_compare.sh
```

## Forbidden

1. Accepting VM-only or native-only success.
2. Softening the `STAGE4_SERVER` line without updating `029.1`.
3. Claiming HTTP protocol parity.

## Verification

Observed pass of the compare script on the development host.
