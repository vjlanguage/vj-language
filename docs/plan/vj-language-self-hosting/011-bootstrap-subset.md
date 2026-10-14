# VJ-BOOT-011 — Bootstrap language subset

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Freeze the first bootstrap language subset so compiler tools use public language capabilities rather than compiler-private extensions.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 011.1 | inventory required features | subset matrix | each feature has owner |
| 011.2 | inventory forbidden/deferred features | exclusion list | accidental dependency scan |
| 011.3 | define target/runtime matrix | supported targets | clean compile matrix |
| 011.4 | create positive corpus | source fixtures | all compile |
| 011.5 | create negative corpus | reject fixtures | unsupported syntax rejects |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | language contract and compiler tool needs |
| E1 | subset/exclusion files |
| E2 | feature gate and forbidden-use scanner |
| E3 | VM/native compile/run parity |
| E4 | shadow frontend compiles only subset source |
| E5 | subset version and extension policy |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Minimality | no unnecessary feature admitted | `planned` |
| Sufficiency | shadow tools expressible | `planned` |
| Stability | versioned subset contract | `planned` |
