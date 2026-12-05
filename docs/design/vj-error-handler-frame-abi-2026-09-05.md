# Historical HTTP error-frame sidecar

<!-- VJ-DOC-SCOPE: historical record; reviewed 2026-12-06 -->

This September 2026 ABI proposal belongs to the legacy LLVM/native HTTP
runtime. Its former “active P4-03 design contract” heading is not current
authority for the selected C++ component product. The sidecar registration and
route-plan dispatch remain in `src/runtime/vj_native_net.cpp`; the selected
product owners are mapped in
[`vj-current-architecture-2026-11-09.md`](vj-current-architecture-2026-11-09.md).

Maintained legacy-runtime probes cover registration invalidation and native
route-plan behavior:

- `tests/doctest/runtime/test_native_route_plan_generation.cpp`
- `tests/runtime/test_native_runtime_strings.cpp`

Those probes do not establish the former proposal's full VJBlog error-middleware
parity, stale-call fallback, or zero-materialization acceptance gate.
