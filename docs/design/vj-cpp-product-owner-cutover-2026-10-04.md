# C++ product ownership boundary

<!-- VJ-DOC-SCOPE: historical source map; reviewed 2026-12-05 -->

The October command-routing table and artifact failure reproduction are stale;
their cited acquisition directory is not present in this checkout. Current
product routing is mapped in [the current architecture](vj-current-architecture-2026-11-09.md).

The active source path is owned by `src/main.cpp`, the checked C++ product
runner, and `build/runtime.zig`. Explicit artifact reading and validation use
the checked artifact reader. Rust/Cargo remains a separate implementation
scope. The architecture map does not certify complete language, package,
debugger, platform, or performance acceptance.

Do not use the former October cutover gates or entry ownership table as current
routing evidence. Verify a specific command against its current CLI branch and
build owner.
