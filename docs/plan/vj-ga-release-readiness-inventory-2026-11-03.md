# GA Release Readiness Inventory

Snapshot 2026-11-03 (rc.1 update). Subject: **v1.0.0-rc.1**, commit `5413d15e` on
`release/v1.0.0-rc`, producer `95c9ce25…7141`, target `aarch64-macos.27.2...27.2-none`
(native). Release decision: **not ready**. For the 25 active gates:
**8 passed, 0 failed, 17 unverified**; evidence closure
**8/25 = 32.00%**.

The previous snapshot measured the historical GA1 binary (`837224c9…`):
1 passed, 3 failed, 22 unknown. GA1 cannot become GA
because it reports `beta.1`, source provenance has not been independently
established, and it fails C08. The `false` flags in its `CPP-BUILD.json`
are a scope declaration for a runtime-input receipt; they do not themselves
prove formal release rejection or source-provenance failure.
The frozen rc.1 candidate replaces it as subject with the current GitHub Release gate catalog. No producer-specific result was inherited: every rc.1 pass below was
re-established on the rc.1 binary. The GA1 snapshot is preserved unchanged in
[its JSON record](metrics/vj-ga-release-readiness-inventory-20261103.json).

This is a provisional minimum inventory derived from the existing VJ-only and
cross-runtime correctness verifiers, release identity evidence and the user's
required workload and measurement scope. It is not yet an exhaustive approved
product contract: supported targets, public language/stdlib scope and performance
thresholds still require reconciliation. Do not call this percentage complete
GA readiness or infer calendar effort from it. The C passes cover the native
ARM64 macOS target only; if the fixed target matrix (R05) adds x86, those gates
must be re-established for each added target.

Release is allowed only after the inventory is reconciled with the complete
declared support contract and **every applicable gate passes for the same frozen
release candidate and each target**, release files match that candidate, and
no GA blocker remains. A different producer invalidates prior producer-specific
pass claims until reverified. Record each evidence identity and verifier output.

| ID | Area | Pass criterion | Status | Current evidence / next action |
|---|---|---|---|---|
| R01 | Release | Declared GA asset and binary hash verified | unknown | rc.1 binary and stdlib hashes recorded; no release archive staged or verified yet. GA1 asset result does not transfer. [Evidence](evidence/rc-freeze-20261103-local/identity.json) (unavailable) |
| R02 | Release | GA version agrees across binary, tag and release metadata | unknown | Binary, VERSION, CHANGELOG and VERSION-NOTES all report v1.0.0-rc.1; no tag or release metadata created yet. Version-sync check also flags two missing docs/CONTRIBUTING.md lines. [Evidence](evidence/rc-freeze-20261103-local/identity.json) (unavailable) |
| R04 | Release | Frozen source, build recipe and producer identity reproducible | unknown | Source commit, tree, toolchain and build configuration recorded; reproducibility not yet shown by an independent rebuild yielding the same hash. [Evidence](evidence/rc-freeze-20261103-local/identity.json) (unavailable) |
| R05 | Release | Supported target matrix explicitly fixed and native target validation complete | unknown | Only aarch64-macos.27.2...27.2-none (native) is built and verified; supported target matrix not yet fixed. [Evidence](evidence/rc-freeze-20261103-local/identity.json) (unavailable) |
| L01 | Language | Transitive semantic checking and no effects before admission | unknown | No complete same-release evidence authenticated. |
| L02 | Language | Language and public API conformance for declared supported subset | blocked | No current GA language/API subset is declared. The retained language reference is explicitly historical; the accepted agent-first direction calls for a bounded language core and backend plus automation validation but does not select the supported syntax/API contract. Freeze that scope before deriving a conformance suite. [Direction](../design/vj-agent-first-direction-2026-10-02.md) · [Reference status](../reference/language-reference.md). |
| L03 | Language | Declared standard library and package public contract | unknown | Full declared scope and evidence not authenticated. |
| C01 | VJ correctness | Source/program/AOT service responses and effects | passed | Service gate: source/program/AOT, 8 Express and 98 Blog validated responses per lane, input stability verified. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C02 | VJ correctness | Blog application source/program/AOT execution | passed | Blog gate: 75 cases per lane across 42 routes, 0 mismatches, source/program/AOT. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C03 | VJ correctness | Worker execution, results and side effects | passed | Worker gate: 18 validated cases across source/program/AOT. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C04 | VJ correctness | HTTP computation cancellation and JIT execution | passed | Cancellation gate: 9/9 observations; the matrix alone shows no request-bound JIT lane, closed by warmed request JIT passing in source and program. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C05 | VJ correctness | Cleanup, resource release and HTTP drain | passed | Cleanup 3/3 lanes and HTTP drain 9/9 cases. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C06 | VJ correctness | Host effect boundaries and failure propagation | passed | Host-effect success and failure fixtures pass in source/program/AOT. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C07 | VJ correctness | Package mutation and cycle rejection | passed | Package invalidation (2 mutations, 12 observations) and cycle rejection before user effects. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C08 | VJ correctness | Provider invalidation and artifact immutability | passed | Provider invalidation and artifact immutability pass; the GA1 missing-checked-import-edge failure does not reproduce on rc.1. Target scope: aarch64-macos.27.2...27.2-none (native). [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| C09 | VJ correctness | GC roots, cancellation, checked fallback and deoptimization | unknown | VJ-only gate passed but does not exercise GC stress, checked fallback or the deoptimization matrix; still unauthenticated for rc.1. [Evidence](evidence/rc1-arm64-vj-prerequisite-20261103-local/gate.json) (unavailable) |
| X01 | Cross-runtime | Express-shaped HTTP matching response and effects | unknown | Full gate requires 53 matched cases per runtime. Not yet run for rc.1. |
| X02 | Cross-runtime | Blog source/program/AOT matching response and effects | unknown | Full gate requires 75 matching pairs for each lane. Not yet run for rc.1. |
| X03 | Cross-runtime | Worker source/program/AOT behavior and timing | unknown | Full gate requires 18 paired cases and timing contract. Not yet run for rc.1. |
| X04 | Cross-runtime | HTTP drain and computation cancellation equivalence | unknown | Full paired drain and computation evidence not authenticated. Not yet run for rc.1. |
| X05 | Cross-runtime | Blog concurrency correctness | unknown | Full gate requires separate concurrency evidence. Not yet run for rc.1. |
| P01 | Performance | Predeclared native-target startup, throughput, p95, CPU and memory thresholds | unknown | Thresholds and exact target scope require authenticated agreement. Not yet run for rc.1. |
| P02 | Performance | Equivalent repeated post-correctness measurements with CI | unknown | Original GA quantitative report missing; no current comparable Node result. Not yet run for rc.1. |
| D01 | Delivery | Install, upgrade, known limits, support and rollback documentation | unknown | Verify actual release package and documentation together. Not yet run for rc.1. |
| D02 | Delivery | Release blockers and evidence closure independently replayed | unknown | Full original report is missing and no same-producer full replay exists. Not yet run for rc.1. |

Full source of truth: [rc.1 machine-readable inventory](metrics/vj-ga-release-readiness-inventory-20261103-rc1.json). Existing gate implementations: [VJ-only prerequisite](../../scripts/checks/product/check_vj_complete_correctness_gate.py) and [cross-runtime correctness](../../scripts/checks/product/check_vj_full_replacement_correctness_gate.py). The rc.1 VJ-only cohorts were acquired with [the parameterized assembler](../../scripts/maintenance/assemble_current_arm64_vj_prerequisite.py) and [the warmed request JIT acquirer](../../scripts/maintenance/acquire_warmed_request_jit.py).
