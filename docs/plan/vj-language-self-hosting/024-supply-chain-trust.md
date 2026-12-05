# VJ-BOOT-024 — Supply-chain and trust checks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

## Objective

Prevent stage builds from silently using the wrong compiler, PATH tool, cache, native library, or generated file.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 024.1 | record stage0/input provenance | provenance manifest | all inputs hashed |
| 024.2 | pin compiler/tool/library identities | policy file | drift fails gate |
| 024.3 | scan generated artifacts | artifact policy | unexpected files rejected |
| 024.4 | verify signatures/checksums | trust gate | tamper negative |
| 024.5 | integrate before release | release check | promotion blocked on failure |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | release and stage0 provenance contract |
| E1 | manifest/scanner/verifier implementations |
| E2 | tampered archive, wrong PATH, stale cache negatives |
| E3 | clean stage and target comparison |
| E4 | release workflow consumes trust gate |
| E5 | published provenance and limitation record |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Provenance | compiler/dependency identity complete | `planned` |
| Fail closed | tampering/drift rejected | `planned` |
| Promotion | trust gate mandatory | `planned` |
