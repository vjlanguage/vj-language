# VJ-BOOT-012 — Bootstrap standard library slice

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

## Objective

Implement the strings, bytes, collections, path, file, process, JSON, diagnostics, and deterministic-hash capabilities required by bootstrap tools.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 012.1 | map module dependencies | stdlib slice graph | no compiler cycle |
| 012.2 | implement core values/bytes | VJ modules | malformed/ownership tests |
| 012.3 | implement path/file/process | public std modules | relocation/failure tests |
| 012.4 | implement serialization/hash | deterministic modules | repeated output parity |
| 012.5 | package bootstrap stdlib | archive contents | stage0 loads it |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | subset and public stdlib contracts |
| E1 | VJ modules and C ABI dependencies |
| E2 | invalid path, process failure, malformed JSON negatives |
| E3 | VM/native output and cleanup parity |
| E4 | stage0 clean archive consumes slice |
| E5 | package manifest and deferred API list |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Functional | all bootstrap consumers run | `planned` |
| Safe | errors/ownership fail closed | `planned` |
| Relocatable | no developer-local paths | `planned` |
