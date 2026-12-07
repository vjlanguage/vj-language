# Rust runtime values, roots, and native closures

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-05 -->

Rust runtime values and roots are owned by `ExecutionState` in
`engine/src/execution.rs`. `ManagedHeap` provides generation-checked heap IDs
and collection over roots supplied by the execution-state owner. Native
closures are created and invoked through the native baseline backend.

Current owners and focused probes:

- [Execution state, native roots, and task arena](../../engine/rust/src/execution.rs)
- [Managed heap](../../engine/rust/src/managed_heap.rs)
- [Native baseline backend](../../engine/rust/src/native_baseline.rs)
- [Native float closure test](../../engine/rust/src/native_float_closure_test.rs)
- [Native unit-enum closure test](../../engine/rust/src/native_unit_enum_closure_test.rs)
- [CLI closure and async route tests](../../engine/rust/tests/cli.rs)

These sources cover selected closure, root, and task paths. They do not by
themselves establish full VJBlog native parity or collection safety for every
generated-code path. The former `MakeClosure`-unsupported status and cited
September reproduction target are stale; the acquisition directory is absent.
