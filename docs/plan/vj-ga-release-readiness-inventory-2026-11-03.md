# GA Release Readiness Inventory

Snapshot 2026-11-03. Release decision: **not ready**. For the 26 provisional minimum gates: **1 passed, 3 failed, 22 unverified**; evidence closure **1/26 = 3.85%**.

This is a provisional minimum inventory derived from the existing VJ-only and
cross-runtime correctness verifiers, release identity evidence and the user's
required workload and measurement scope. It is not yet an exhaustive approved
product contract: supported targets, public language/stdlib scope and performance
thresholds still require reconciliation. Do not call this percentage complete
GA readiness or infer calendar effort from it. The historical GA1 binary is the
subject; candidate-producer passes are scoped supporting evidence only.

Release is allowed only after the inventory is reconciled with the complete
declared support contract and **every applicable gate passes for the same frozen
release candidate and each target**, release files match that candidate, and
no GA blocker remains. A different producer invalidates prior producer-specific
pass claims until reverified. Record each evidence identity and verifier output.

| ID | Area | Pass criterion | Status | Current evidence / next action |
|---|---|---|---|---|
| R01 | Release | Declared GA asset and binary hash verified | passed | Recovered x86 binary matches the requested SHA-256. [Evidence](evidence/current-ga1-release-recovery-20261103-local/recovery.json) |
| R02 | Release | GA version agrees across binary, tag and release metadata | failed | GA1 asset reports beta.1; reconcile before release. [Evidence](evidence/current-ga1-release-recovery-20261103-local/recovery.json) |
| R03 | Release | Formal release and source provenance accepted | failed | Recovered manifest reports formalReleaseAccepted=false and sourceProvenanceAccepted=false. [Evidence](evidence/current-ga1-release-recovery-20261103-local/recovery.json) |
| R04 | Release | Frozen source, build recipe and producer identity reproducible | unknown | Exact source provenance is not established. [Evidence](evidence/current-ga1-release-recovery-20261103-local/recovery.json) |
| R05 | Release | Supported target matrix explicitly fixed and native target validation complete | unknown | Scope and per-target results require confirmation. |
| L01 | Language | Transitive semantic checking and no effects before admission | unknown | No complete same-release evidence authenticated. |
| L02 | Language | Language and public API conformance for declared supported subset | unknown | Define subset and authenticate the conformance suite. |
| L03 | Language | Declared standard library and package public contract | unknown | Full declared scope and evidence not authenticated. |
| C01 | VJ correctness | Source/program/AOT service responses and effects | unknown | Candidate scoped checks pass; historical GA producer and full gate not authenticated. [Evidence](evidence/x86-region-suspend-service-20261103-local/result.json) |
| C02 | VJ correctness | Blog application source/program/AOT execution | unknown | Candidate VJ-only 225/225 cases and 42/42 routes per lane pass; same-release manifest replay and paired Node equivalence remain unverified. [Evidence](evidence/x86-candidate-blog-routes-gate-20261103-local/plan.json) |
| C03 | VJ correctness | Worker execution, results and side effects | unknown | Candidate VJ-only worker passed 18/18 cases across 3 lanes; same-release full prerequisite and producer binding remain unverified. [Evidence](evidence/x86-candidate-worker-gate-20261103-local/plan.json) |
| C04 | VJ correctness | HTTP computation cancellation and JIT execution | unknown | Candidate nine cancellation observations plus warmed request-specific JIT replay pass 2/2 lanes; same-release full prerequisite remains unverified. [Evidence](evidence/x86-candidate-warm-jit-gate-20261103-local/plan.json) |
| C05 | VJ correctness | Cleanup, resource release and HTTP drain | unknown | Candidate cleanup 3/3 lanes and Blog drain 9/9 scenarios pass; the complete same-release prerequisite and producer binding remain unverified. [Evidence](evidence/x86-candidate-blog-drain-20261103-local/plan.json) |
| C06 | VJ correctness | Host effect boundaries and failure propagation | unknown | Candidate host-effect success and failure fixtures pass in 3/3 lanes; same-release complete prerequisite remains unverified. [Evidence](evidence/x86-candidate-package-host-success-20261103-local/plan.json) |
| C07 | VJ correctness | Package mutation and cycle rejection | unknown | Candidate package mutation 12/12 observations and cycle fixture pass; same-release complete prerequisite remains unverified. [Evidence](evidence/x86-candidate-package-host-success-20261103-local/plan.json) |
| C08 | VJ correctness | Provider invalidation and artifact immutability | failed | GA1 source/program/AOT provider application admission fails with a missing checked import edge; candidate passes the same fixture. [Evidence](evidence/ga1-original-release-boundary-checks-20261103-local/plan.json) |
| C09 | VJ correctness | GC roots, cancellation, checked fallback and deoptimization | unknown | Full same-producer safety matrix not authenticated. |
| X01 | Cross-runtime | Express-shaped HTTP matching response and effects | unknown | Full gate requires 53 matched cases per runtime. |
| X02 | Cross-runtime | Blog source/program/AOT matching response and effects | unknown | Full gate requires 75 matching pairs for each lane. |
| X03 | Cross-runtime | Worker source/program/AOT behavior and timing | unknown | Full gate requires 18 paired cases and timing contract. |
| X04 | Cross-runtime | HTTP drain and computation cancellation equivalence | unknown | Full paired drain and computation evidence not authenticated. |
| X05 | Cross-runtime | Blog concurrency correctness | unknown | Full gate requires separate concurrency evidence. |
| P01 | Performance | Predeclared native-target startup, throughput, p95, CPU and memory thresholds | unknown | Thresholds and exact target scope require authenticated agreement. |
| P02 | Performance | Equivalent repeated post-correctness measurements with CI | unknown | Original GA quantitative report missing; no current comparable Node result. |
| D01 | Delivery | Install, upgrade, known limits, support and rollback documentation | unknown | Verify actual release package and documentation together. |
| D02 | Delivery | Release blockers and evidence closure independently replayed | unknown | Full original report is missing and no same-producer full replay exists. |

Full source of truth: [machine-readable inventory](metrics/vj-ga-release-readiness-inventory-20261103.json). Existing gate implementations: [VJ-only prerequisite](../../scripts/checks/product/check_vj_complete_correctness_gate.py) and [cross-runtime correctness](../../scripts/checks/product/check_vj_full_replacement_correctness_gate.py).
