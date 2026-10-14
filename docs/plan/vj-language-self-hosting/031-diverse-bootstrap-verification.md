# VJ-BOOT-031 — Diverse bootstrap verification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Verify stage builds from multiple trusted bootstrap roots and build
environments, rather than trusting one compiler and one host.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 031.1 | define accepted bootstrap roots | root matrix | C++ and published stage0 listed |
| 031.2 | define independent build environments | environment matrix | macOS/Linux roles explicit |
| 031.3 | compare stage outputs | comparison report | frontend/IR/manifest equivalence |
| 031.4 | isolate platform differences | normalization policy | signatures/linkers separated |
| 031.5 | define independent verifier ownership | verifier and trust boundary | the verifier is not silently the compiler under test |
| 031.6 | integrate release promotion | diverse rebuild gate | unexplained mismatch blocks release |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | stage matrix, release profile, and reproducibility contract |
| E1 | root/environment configuration and verifier |
| E2 | wrong-root, tampered-archive, and platform mismatch negatives |
| E3 | independent stage2 and normalized archive comparison |
| E4 | release workflow runs the diverse verification gate |
| E5 | promotion report records all roots and exceptions |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Diverse roots | more than one trusted bootstrap path | `planned` |
| Diverse hosts | independent macOS/Linux builds | `planned` |
| Promotion-safe | unexplained differences block release | `planned` |
