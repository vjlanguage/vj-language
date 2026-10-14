# VJ-BOOT-027 — Stage component matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Objective

Define separate stage ownership for the compiler, standard library, bootstrap
driver, host tools, runtime bridge, and target artifacts. Record build, host,
and target triples for every component.

## Tasks

| ID | Task | Output | Verification |
| --- | --- | --- | --- |
| 027.1 | inventory stage components | component matrix | no component is unclassified |
| 027.2 | assign stage owners | stage ownership table | compiler/stdlib/tools separated |
| 027.3 | record build/host/target triples | target matrix | cross-build roles explicit |
| 027.4 | map ABI and fallback | boundary table | every stage has a fallback |
| 027.5 | classify bootstrap tiers | tier matrix | stage0-safe, compiler-support, frontend-dependent, and compiler-private roles are explicit |
| 027.6 | separate compiler-support and user runtimes | runtime boundary table | compiler bootstrap does not imply user-runtime migration |
| 027.7 | integrate matrix into stage manifests | manifest schema | stage output identifies owners |

## Evidence chain

| Evidence | Required proof |
| --- | --- |
| E0 | VJ-BOOT-001 ownership inventory |
| E1 | checked-in component and triple matrices |
| E2 | missing-owner and unsupported-triple negatives |
| E3 | stage manifest agrees with actual build inputs |
| E4 | bootstrap driver and release profile consume the matrix |
| E5 | ownership review records unresolved components |

## Completion table

| Criterion | Required evidence | Status |
| --- | --- | --- |
| Granularity | compiler, stdlib, tools, runtime, packaging separated | `planned` |
| Triples | build/host/target are explicit | `planned` |
| Fallback | each stage boundary has a recovery path | `planned` |
