# Native build acceleration (historical)

This draft records the legacy C++ native-build bottlenecks and proposed
incremental-cache and parallel-build work. Its status, commands, measurements, and
implementation steps are historical, not current guidance.

Current owners: [CLI entry](../../src/main.cpp),
[native code generator](../../src/codegen/native_codegen.cpp),
[build graph](../../build.zig), and [guarded build wrapper](../../scripts/maintenance/vj_build.sh).
