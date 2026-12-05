# Native service queued cancellation and input ownership qualification

As of 2026-10-19T05:22:25.746916+00:00. **RED; goal active; complete replacement correctness remains open.**

[Observation](../plan/metrics/vj-progress-observation-2026-10-19-host-retirement.json) · [Raw verification](../plan/evidence/host-retirement-20261019T050036Z/verification.json) (unavailable) · [Byte seal](../plan/evidence/host-retirement-20261019T050036Z/seal.json) (unavailable) · [Design](../design/vj-native-service-retirement-2026-10-19.md).

## Measured development movement

| Indicator | Baseline | Current | Acceptance and remaining gap |
|---|---|---|---|
| Original final conditions | 3/8 accepted | 3/8 accepted | 0 final conditions closed; G4/G5/G8 open; G6/G7 unknown |
| Known blocker families | 2 open | 2 open | Inventory is not exhaustive |
| Bcrypt queue control, same real native backend | 5 native entries including fixture setup; 2 cancelled jobs still execute | 3 entries including setup; neither cancelled job executes | Fast differential and Safe repaired controls pass |
| Bcrypt worker C++ string copies after parked completion | 6 allocations; injected failure aborts in noexcept verify | 0 allocations; injected worker allocation failure passes | Two confirmed behavior defects repaired; no runtime-speed claim |
| Native service controls | No dedicated service fixture | 4 groups × 2 configurations pass; 3 prepublication allocation failures per build recover | Queued cancellation, independent work, detached filesystem input/effects, quiescent close; active close remains open |
| Ordinary package population | Previous producer generation | 43 cases /86 configurations /1,082 commands requalified | 0 new package cases; full package/transition audit remains open |
| Ordinary Express/Blog | Previous producer generation | 480 validated responses /24 clean exits; six reset controls replayed | Current status/body/headers/effects/exit checks; no larger stress-workload claim |
| Component /Blog migration heap diagnostics | Previous producer generation | 0 leaked blocks /0 bytes in both builds | Diagnostic only; application memory metric remains unknown |
| Performance | 0 accepted /6 unknown | 0 accepted /6 unknown | All Node ratios unknown; no Node comparison |

Counts overlap and do not measure equal amounts of work. Requalification preserves existing behavior; it is not new functionality or an overall completion percentage.

## Evidence and decision

Workloads are the fixed maintained package, ordinary Express-shaped HTTP, Blog, promotion and cancellation population. Exact source and package identities, Fast/Safe build configuration, commands, inputs and producer hashes are bound by the linked verification, `final-source-manifest.json`, `final-fast-products.json` and `final-safe-products.json`. Both ordinary products are freshly rebuilt. Prior producer results remain historical.

The confirmed owner defect was unconditional bcrypt execution before observing cancellation, plus allocating string copies inside a noexcept verifier. The repair checks cancellation before native entry, borrows already-owned strings, constructs native input before publishing a Task, and destroys inputs before terminal publication. It keeps the canonical native-operation/Task/root owners. Confidence is high for the acquired controls: exact native-entry diagnostics, retained failing executable and exception stack, Fast/Safe assertions, independent raw-response/SQL replay and byte seals. Expected improvement is elimination of observed obsolete native work and the reproduced C++ allocation-failure termination; startup, throughput, latency, CPU and memory effects remain unknown.

## Remaining acceptance

- Complete package/artifact/transition/fallback/invalidation acceptance audit.
- Qualify reference roots and fallback across optimized, trace and AOT paths beyond the current typed/baseline GC cases.
- Establish active-close and running-native physical-retirement evidence for filesystem and bcrypt. Running calls are not forcibly interrupted; filesystem cancellation is not rollback. Notifications alone do not prove retirement.
- Only after complete replacement correctness, acquire every required startup/runtime lane and independent Node performance comparison.

The original historical reset failure remains unattributable; it is not claimed repaired. Environment-file work remains independent. Evidence/generated increment budgets are 8/4 GiB, fixtures 16 MiB, and shared build roots are reused. Storage sampling is not a continuous peak measurement. All retained acquisitions are terminal. No release, push or Node performance acceptance is claimed.
