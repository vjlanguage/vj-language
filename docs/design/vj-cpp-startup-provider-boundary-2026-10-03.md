# Historical C++ LLVM provider investigation

<!-- VJ-DOC-SCOPE: historical record; not current product guidance; reviewed 2026-12-06 -->

This October 2026 investigation concerned an LLVM-backed C++ compiler provider
and `NativeContinuationCompiler`. Those source owners are absent from the
current checkout. The ordinary C++ product is assembled by the guarded Zig
build and runs the checked component runtime; see the
[`current architecture map`](vj-current-architecture-2026-11-09.md).

The recorded provider-linking candidate, comparison and diagnostic measurements
are historical. Their acquisition files are unavailable here, so their source
identity, numbers and qualification cannot be reverified from this checkout.
They are not evidence for current startup cost, platform support, or product
acceptance. The remaining CMake entry under `engine/cpp/codegen` belongs to the
retired standalone build graph; the root `engine/cpp/CMakeLists.txt` rejects
that build and directs builds through `scripts/maintenance/vj_build.sh`.
