# C++20 embedding API

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

VJ project-owned embedding code is built as C++20. The maintained public
surface is under `include/vj/**/*.hpp`; the implementation and build targets
under `src/` and `build/` are also C++20. Vendor and operating-system C ABIs
remain private implementation dependencies.

## Build and header checks

```bash
zig build
zig build test-cpp20-public-api
make check-cpp20-public-headers
```

The public-header gate compiles every project header as an isolated C++20
translation unit. Headers that require an optional backend are compiled with
that backend's explicit production context.

## Porting an embedder

1. Compile the embedding translation units as C++20 and link the C++ runtime
   library selected by the Zig build.
2. Include the `.hpp` public headers directly; do not wrap them in a broad
   `extern "C"` block.
3. Replace raw owner lifetimes with the move-only guards in the `*_view.hpp`
   headers, such as `RuntimeGuard`, `VmGuard`, `WorkflowRuntimeGuard`,
   `WorkflowVmInstanceGuard`, and `SandboxGuard`.
4. Replace application-side callback casts with the typed adapters in
   `workflow_callback_view.hpp`, `parallel_view.hpp`, `logging_view.hpp`, and
   related view headers. Callback adapters must outlive the runtime that
   stores their `user_data` pointer.
5. Treat enum views as scoped C++ enums and keep raw ABI structs only at the
   narrow bridge boundary.

This is a breaking migration for source embedders. The C++20 public API work
is tracked in `docs/plan/cpp20-native-source-purge-matrix.md`; downstreams
should port before consuming a release that closes the remaining public-API
deletion gates.
