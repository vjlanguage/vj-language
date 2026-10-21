# Final-goal acceptance audit — host linking checkpoint

Date: 2026-10-17 Asia/Singapore. Preserve the original eight conditions and v1
indicator populations. Counts are evidence states, not effort or completion rates.

| Original final condition | Disposition | Current evidence and remaining limit |
|---|---|---|
| 1. Legacy architecture no longer owns ordinary execution | Unproven | Current services use checked C++ execution; complete production-owner retirement has not been audited. |
| 2. Express and Blog use the unified package/runtime model | Passed for integration | Express and Blog migration/API/worker pass ordinary source integration; scoped source/program/AOT service gates pass. Full application equivalence remains unproven. |
| 3. Five coordinated mechanisms | Unproven | Scoped tier tests pass; complete service promotion, invalidation and fallback qualification remains absent. |
| 4. Packages, artifacts, promotion, fallback and invalidation | Unproven | Scoped tests pass; full package/global/export and cross-lifecycle evidence remains absent. |
| 5. Lifecycle, cancellation, GC, host effects and shutdown | Unproven | The two previously observed failures are repaired and current required suites pass. Wider active-query/shutdown races, exhaustive host effects and lifecycle/GC interactions remain unproven. |
| 6. Source-cold and artifact startup independently pass | Unproven | No accepted equivalent quantitative acquisition. |
| 7. Throughput, p95, CPU and memory independently pass | Unproven | All six performance categories and Node ratios remain unknown. |
| 8. Current equivalent evidence for every result | Unproven | Current scoped acquisitions are authenticated; final equivalent evidence is incomplete. |

## Confirmed root cause and repair

ReleaseSafe requested WalFullLocal, but the loaded policy pointer selected
RollbackFull. The object and linked file preserve pointer addends 0/56/112; the
Zig Mach-O weak-binding records encode zero for every pointer. Loading collapses
the three addresses to the policy array base. This was a host-linker defect, not
SQLite refusing WAL. The independent cross-translation-unit fixture reproduced
lost interior offsets before repair.

The configured macOS runtime executable recipe now compiles its existing sources
with Zig, constructs final Darwin archives with LLVM's llvm-libtool-darwin, and
links through the SDK Clang driver with the explicitly selected native linker.
The installed CLI, runtime suite executables and relocation probe share that link
boundary. Archive boundaries and member order are preserved; a 49-member acquisition
also verifies unchanged concatenated object bytes. No SQLite policy rewrite,
visibility hiding, disabled safety check or runtime selector was introduced.

The native compiler, linker and archiver are tracked file inputs. SDKSettings.json,
6,837 SDK stubs and reachable symlink identities are authenticated for caching;
cycle handling and strict read failures are tested. Native product builds execute
the relocation probe; cross builds do not attempt to execute foreign artifacts or
claim they are host-qualified.

## Current evidence

Cohort: `docs/plan/evidence/safe-wal-attribution-20261016T225244Z/`.
Current ReleaseFast CLI SHA-256:
`5753defe5fd4b29d3f4ef0d8c774c4b794fb899e17c1d4273c32e2cc4aac697d`.
The installed file is executable and matches the installed compiler alias.

- Guarded final ReleaseFast product/database: passed (`fast-final.*`).
- Guarded final ReleaseSafe product/database: passed (`safe-final.*`).
- Cross-unit loaded weak interior pointers: passed in both configurations.
- Ordinary source/program/AOT services: passed scoped gate, 237 validated responses;
  cancelled requests count zero. Each lane observes matched blocked-effect cancel,
  absence of abandoned writes, recovery, integrity and graceful shutdown.
- Current service acquisition records 3,820 stable input identities and a new
  producer; prior producers remain historical.
- Four SDK identity unit tests and eight progress reporter unit tests pass.
- Scoped C++/build and Python reviews report no remaining source blockers.

Both registered blockers meet their stated closure conditions: native cancellation
continues passing current three-lane gates, and the WAL root cause is attributed
and repaired with both maintained configurations passing. This is not an exhaustive
inventory of all remaining work. G is 1 passed / 7 unproven; R is 4/4; I is 4/4;
C is 12/12; B is 0 known open; P is 0 accepted / 6 unknown.

## Qualification limits

An additional ASan/UBSan attempt is rejected before compilation by the pre-existing
`buildCppDirectCodeOwner` sanitizer qualification guard. It did not execute and does
not establish sanitizer safety. TSan and new cross-platform release qualification
are also unproven. Do not remove a guard or infer these results from normal suites.
Full replacement correctness, quantitative performance and the overall goal remain
open. No new Node comparison ran.
