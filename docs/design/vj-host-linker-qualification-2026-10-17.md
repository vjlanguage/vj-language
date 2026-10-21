# Host linker qualification

Status: implemented and scoped-verified on the current macOS arm64 host. The
boundaries and acceptance plan were recorded before implementation. Other release
targets and sanitizer execution are not newly qualified by this checkpoint.

## Baseline and confirmed root cause

ReleaseSafe database validation reproducibly requested WalFullLocal but selected
RollbackFull. LLDB observes configuration 1 and policy-table index 1, while the loaded
policy pointer is the array base. The object and linked file contain correct pointer
addends 0/56/112. The Zig Mach-O weak-binding records encode zero for all entries;
loading collapses the three pointers to the base. An independent cross-unit C++ weak
interior-pointer fixture fails at index 1 with the previous linker.

Evidence: `docs/plan/evidence/safe-wal-attribution-20261016T225244Z/`. This is a host
linker qualification failure, not SQLite refusing WAL. No policy rewrite, visibility
hiding, optimization reduction or disabled safety check repairs this boundary.

## Compared designs

| Candidate | Observed result | Decision |
|---|---|---|
| Existing Zig Mach-O final link | Loses weak-binding addends at load | Retire for selected macOS runtime executables |
| Zig LLD / new-linker flags | Both rejected as unsupported for Mach-O | Not available in the installed driver |
| LLVM LLD 18 / 22 final link | Rejects current SDK arm64e.x1 TAPI targets | Not qualified for this SDK |
| Native SDK linker with original static containers | Rejects non-eight-byte-aligned archive members | Requires a Darwin archive owner |
| Native Apple libtool reading those containers | Warns and drops misaligned members; missing symbols | Reject; retain failure evidence |
| LLVM llvm-libtool-darwin archives plus SDK Clang/ld | Cross-unit probe, both maintained configurations and ordinary services pass | Selected shared host-link boundary |

LLVM's [Darwin archive tool](https://llvm.org/docs/CommandGuide/llvm-libtool-darwin.html)
provides the archive owner. LLVM's
[Mach-O relocation implementation](https://reviews.llvm.org/D95121) and Apple's
[fixup handling](https://github.com/apple-oss-distributions/dyld/blob/main/common/MachOFile.cpp)
separate symbols and addends. SQLite's
[journal-mode contract](https://www.sqlite.org/pragma.html#pragma_journal_mode)
requires inspecting the returned mode. These comparisons produced the implemented
host build boundary and its loaded-pointer regression.

## Boundaries, invariants and migration

- One C/C++ source/dependency recipe remains in the guarded Zig graph. It compiles
  source objects with the existing target, safety and sanitizer settings. A static
  object container is an intermediate product, never the final executable owner.
- A cloned module owns its filtered source list and resets cached graph state;
  shared compiler/library modules are not mutated. Unsupported source forms fail.
- LLVM's llvm-libtool-darwin constructs each final Darwin archive separately.
  Preserve archive boundaries, member order and object bytes; only the root object
  archive is force-loaded. A 49-member acquisition verifies ordered names and exact
  concatenated object bytes, independently of the functional gates.
- The SDK Clang driver explicitly selects the resolved native linker with
  `-fuse-ld`. Preserve architecture, minimum OS, frameworks, library dependencies,
  required/weak flags, rpaths and selected sanitizer link runtimes. Unsupported
  required combinations fail visibly. A native failure never falls back to Zig.
- Installed product commands, maintained runtime executables and the relocation
  probe share this finalization function. Existing non-macOS compilation and runner
  behavior remains selected for those object formats; it is not new release proof.
- Execute product qualification only on a compatible native host. Cross builds may
  produce artifacts without trying to execute a foreign probe or claiming its result.
- Resolve compiler/linker/archiver once and track their exact files. Authenticate
  SDKSettings.json and all reachable TAPI stubs plus symlink target identities.
  Deterministic directory traversal follows links, terminates cycles and fails on
  unreadable or broken inputs. The generated identity is a native-link cache input.
- No runtime tier, package format, value representation, managed lifetime,
  concurrency contract or language API changes here. No alternate execution selector
  or runtime adapter is added. Failed acquisitions remain retained as evidence.

Benefit: reliable backend/database host behavior and inspectable build provenance.
Placement: build tooling and maintained tests. Complexity cost: one final-link owner,
SDK identity acquisition and adapting run/install dependencies; no duplicated source
or runtime ownership. Quantitative speed and memory improvement remain unknown.

## Verified acceptance and limits

- Retained original failing binary identity, baseline and debugger/object/bind data.
- Cross-unit loaded weak interior-pointer fixture fails before repair, then passes
  with the shared final-link owner in ReleaseFast and ReleaseSafe.
- Guarded final product/database suites pass both configurations (4/4 fixed cases).
- Default CLI install succeeds; executable mode and compiler alias match; new binary
  SHA-256 is authenticated in `producer-final.json`.
- Reacquired ordinary source/program/AOT service gates pass 237 validated responses,
  blocked-effect cancellation, persisted-effect checks, recovery and graceful exits.
  Acquisition records 3,820 stable observed input identities.
- Four SDK identity tests and eight quantitative reporter tests pass; scoped C++/build
  and Python reviews report no remaining source blockers.
- Additional ASan/UBSan attempt stops at the existing direct-code sanitizer
  qualification guard before compilation. It did not execute; sanitizer and broader
  cross-release acceptance remain unproven. The guard was not removed or bypassed.

The previous WAL blocker closes under its recorded conditions. Full lifecycle,
production-owner retirement, complete package/tier correctness and quantitative
performance acceptance remain open. No Node comparison ran.
