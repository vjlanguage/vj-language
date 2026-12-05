# Rust Native Typed-Frame Refactor

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

Status: implementation in progress; current-source V3-05 qualification is
unverified. R432 passed for a clean frozen source tree on 2026-12-01. The
ordinary product route is C++ as documented in the
[current architecture map](vj-current-architecture-2026-11-09.md). This record
covers the separate Rust Cranelift backend.

## Current boundary

The checked layout registry derives word shape, field offsets, and reference
roots from source and external schemas plus checked constructors. A frozen
`NativeFunctionFramePlan` supplies the same layout, continuation, and callable
facts to lowering and spill construction. The typed-frame path admits only
operations whose shape and use are proven; other values stay in owner-managed
storage.

Owners:

- Layouts: `engine/src/native_frame_layout.rs`.
- Selection, lowering, calls, and continuation spills:
  `engine/src/native_baseline.rs`.
- Checked CFG execution and semantics: `engine/src/execution.rs`.
- Interpreter/native differential fixtures: `engine/src/driver.rs`.
- Eager async-child ordering fixture: `native_async_call_starts_child_before_parent_continues` in `engine/src/driver.rs`.
- C++ structural reference: `engine/cpp/include/vj/component_value_access.hpp`,
  `engine/cpp/include/vj/component_frame.hpp`.

The isolated results under
`docs/plan/evidence/runtime-backend-validation/` qualify individual operation
slices. R432 passed the frozen ten-triplet ARM64 VJBlog service comparison for
the clean source tree at commit `56884e637f5e4bee061c701b74958934fecd5dbc`.
The current `native_frame_layout.rs`, `native_baseline.rs`, and `driver.rs`
contents differ from that source manifest, so the result does not qualify the
current checkout. See the [R432 summary](../plan/evidence/runtime-backend-validation/vjblog-rust-cpp-final-triplets-arm64-20261201-r432/acquisition/summary.json)
and [source manifest](../plan/evidence/runtime-backend-validation/vjblog-rust-cpp-final-triplets-arm64-20261201-r432/acquisition/source-manifest.json).
Neither that result nor the bounded [R274 result](../plan/evidence/runtime-backend-validation/native-async-record-dynamic-owner-frame-arm64-20261130-r274/result.md)
establishes a comprehensive supported-shape matrix or whole-language parity.

## Acceptance

Use owner-managed storage for values whose typed-frame representation and
lifetime are not established by the checked layout and operation plans. The
R432 service comparison qualifies only its frozen source tree and workload;
current-source performance qualification has not been verified. A correctness
subcheck does not establish performance. Intel hosts may run Docker correctness
checks but cannot qualify performance.

The design direction is one checked value layout shared by generated
operations, call/return ABI, suspension, and root scanning. Async child
execution order remains eager: a child reaches its first suspension or
settlement before its parent continues. Root cause and implementation details
from individual acquisitions remain in their dated evidence records.
