# VJ-BOOT-006 — Compiler-facing C ABI subset

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Freeze the smallest stable C ABI usable by VJ-written tools, isolating C++ private types and runtime ownership.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 006.1 | inventory existing public APIs | ABI map | private headers excluded |
| 006.2 | define VM/module/source/diagnostic handles | C header contract | ownership documented |
| 006.3 | define value conversion/release | value ABI | repeated release negative |
| 006.4 | add ABI smoke clients | C/Rust/FFI fixtures | calls and failures work |
| 006.5 | record version policy | ABI evidence | mismatch rejected |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | public ABI and ownership contract |
| E1 | headers, implementation, bindings |
| E2 | invalid handle, mismatch, allocation failure, shutdown tests |
| E3 | VM/native and C/Rust client parity |
| E4 | VJ tool consumes ABI without private C++ include |
| E5 | ABI version and release notes updated |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Stable boundary | no private type crosses ABI | `planned` |
| Ownership | every allocate/release pair tested | `planned` |
| Consumers | at least two external-language smoke clients | `planned` |
