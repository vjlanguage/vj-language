# C++ compilation loader ownership

<!-- VJ-DOC-SCOPE: historical source map; reviewed 2026-12-06 -->

Current C++ module-loader ownership is represented by [`VJModuleLoader`](../../include/vj/module.hpp) and package compilation sessions in [`package_compilation.hpp`](../../include/vj/package_compilation.hpp). Focused loader-state coverage is in [`test_module.cpp`](../../tests/module/test_module.cpp). The former Node comparisons and retained helpers cite unavailable `zig-out/performance` artifacts; their timing and qualification claims are not reproducible here. Its dated migration list is superseded by the [current architecture map](vj-current-architecture-2026-11-09.md).
