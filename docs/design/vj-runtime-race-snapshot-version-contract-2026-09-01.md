# VJ Runtime race snapshot version contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-01

## Scope

This document closes one minimal persisted-state slice of P3-05: the wire
version policy for `VjWorkflowRaceSnapshot`. It does not close the P3-05
workflow-outcome enum row, the general exhaustive-match row, or version rules
for choice, try, parallel, startup, or other snapshot formats.

## Version vocabulary

The version is a stable little-endian `uint64_t` at the start of every race
snapshot. The C++ owner is the scoped
`VjWorkflowRaceSnapshotVersion` enum in `include/vj/workflow_runtime.hpp`.

| Version | Added persisted sections | Read rule |
| --- | --- | --- |
| `LegacyV2 = 2` | Root frames, pending suspensions, selected races, and results | Read the legacy root shape; no scope metadata follows the root header. |
| `TryScopesV3 = 3` | Try-scope counts and records | Read the v3 try-scope section. |
| `TimeoutScopesV4 = 4` | Timeout-scope counts and records | Read the v4 timeout-scope section. |
| `RetryScopeV5 = 5` | Retry scope and retry ownership metadata | Read the v5 retry section. |
| `RetryNestedScopesV6 = 6` | Nested retry try/timeout scopes | Read the v6 nested-scope sections. |
| `RetryParallelScopesV7 = 7` | Retry parallel and for-each scopes | Read the v7 parallel sections. |
| `Current = 8` | Current nested-retry extension | Read the v8 extension only after the v8 version gate. |

## Rules

1. New persisted data is appended; existing field order and meanings never
   change.
2. Each accepted version owns an explicit decoder branch. A newer decoder may
   read v2 through the current version, and a legacy version omits every later
   section.
3. The decoder validates the version before allocating a snapshot. Raw values
   below v2, above the current version, or otherwise not named by the enum are
   rejected.
4. Adding a version requires a new enum member, a version-gated serializer and
   decoder branch, old/new fixtures, and VM/native evidence before the version
   becomes accepted.
5. Version ordering is used only after the raw value has passed the supported
   version check. The owning helpers keep the comparisons typed and prevent
   scattered wire-number literals from defining compatibility policy.

## Root cause and implementation

The race decoder previously mixed a raw integer with repeated magic-number
checks. That made the accepted set and the section gates separate implicit
contracts. `VjWorkflowRaceSnapshotVersion` now owns the accepted set and the
typed section thresholds; serialization emits `Current`, while deserialization
rejects unsupported values before allocation and then uses the shared typed
gates for every race section.

No workaround, compatibility shim, fallback, or alias was added. The existing
v2 layout remains a directly decoded legacy format, and the current format is
still directly decoded by the same owning serializer/decoder pair.

## Evidence

- `zig build test-workflow-runtime-snapshot --cache-dir /tmp/vj-race-snapshot-version-verify --global-cache-dir /tmp/vj-global-race-snapshot-version-verify`
  passed. The C++ snapshot test covers the current format, v2 restoration,
  and rejection of raw versions 1 and 9 before allocation.
- `zig build test-workflow-source-vm-compensation-snapshot --cache-dir /tmp/vj-race-vm-verify --global-cache-dir /tmp/vj-global-race-vm-verify`
  passed with exit code 0.
- `VJ_ARTIFACT_ROOT=<fresh Debug artifact> bash scripts/workflow/tests/control/compensation/snapshot.sh`
  passed with exit code 0 and `workflow native compensation snapshot: PASS`.
- The aggregate durable-workflow checker was not used as completion evidence:
  its build-lock preflight stopped on the host's available-disk watermark
  before dependent rebuilds. The focused checks above ran independently.
