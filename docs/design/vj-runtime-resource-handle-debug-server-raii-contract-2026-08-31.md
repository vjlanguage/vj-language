# Debug server guard boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-06 -->
> **Applicability:** Historical wrapper and backend test record; current runtime cleanup is not established by this checkout.

`DebugServerGuard` remains declared in `include/vj/debug_server_view.hpp`, and `tests/debug/test_diagnostics_abi.cpp` still exercises construction and move. The repository contains declarations for `vj_debug_server_create` and `vj_debug_server_destroy`, but no implementation or maintained build registration for that fixture. The former backend cleanup and passing-target statements describe an earlier checkout; no run evidence is retained here.
