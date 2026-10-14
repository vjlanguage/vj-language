# VJ VM/native semantic parity matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** VJ language foundation, `VJLANG-FOUNDATION-010`

## Contract

The VM and supported native executable backend are two execution strategies for
the same VJ language. A supported source feature must produce the same exit
status, observable stdout, and supported runtime result on both paths. A native
backend failure is not a target limitation when the same feature is part of the
language contract; it is a parity defect that must be fixed at the owning
semantic, IR, runtime, or code-generation layer.

The matrix is executable through:

```bash
python3 scripts/checks/language/check_vj_vm_native_parity.py
```

Each VJ fixture is run once through `vj run` and once through `vj build --emit
exe`; the checker compares exit status, program stdout, and stderr.

## Supported matrix

| Capability | Executable evidence | Status |
|---|---|---|
| Primitive values, calls, returns | `testVmNativeParityCore.vj` | VM/native pass |
| Arrays, tuples, structs, object literals, indexing, mutation | `testArrayLiteralCompositionContract.vj`, `testObjectLiteralCompositionContract.vj` | VM/native pass |
| Closures and function values | `testNativeClosureAbiContract.vj` | VM/native pass |
| `defer`, `throw`, and `finally` control flow | `testDeferStatementNativeContract.vj`, `testDeferTryFinallyContract.vj` | VM/native pass |
| Typed error payloads and ABI transport | `testTypedErrorAbiParityMatrix.vj` | VM/native pass |
| Typed `Map`/`Set`, aggregate values, equality, and allocation retention | `testTypedCollectionsVjValueContract.vj`, `testTypedCollectionsProductAcceptance.vj` | VM/native pass |
| Import/export and cross-module runtime boundary | `testImportBindingContract.vj`, `testModulePackageFfiBoundary.vj`, `testModuleAliasImport.vj` | VM/native pass |
| Generic, interface, macro, comptime, and operator surfaces | Existing rows in `scripts/checks/language/check_vj_vm_native_parity.py` | VM/native pass |
| FFI handle ownership and destruction | `zig build test-ffi` (`27/27`) | Native ABI tests pass; VJ fixture parity is not implied |
| Stage Four tool product + CLI failure matrix | `testStageFourToolProduct.vj`, `testStageFourToolCli.vj` via `make check-vj-stage-four-tool-acceptance` | VM/native pass (Stage Four product row; see `vj-language-stage-four-tool-parity-matrix-row-2026-07-30.md`) |
| `async` / `await` → `std.task` lowering | `testAsyncAwaitServerPipeline.vj` via `make check-vj-async-await` | VM/native pass |

The collection fixtures include allocation pressure while retaining aggregate
values, so the matrix checks observable GC-visible ownership rather than only
short-lived arithmetic.

## Explicitly unsupported or separately owned

- Features rejected by the language contract remain negative compiler fixtures;
  they are not silently treated as VM/native parity failures.
- FFI host callbacks and raw C ABI lifecycle are verified by the native FFI
  suite because they require a host-owned C fixture. The VJ-level module/package
  boundary still participates in the executable matrix.
- JIT tiering, optimizer heuristics, and platform-specific instruction choices
  are implementation details. They must preserve the supported semantic rows,
  but are not separate language meanings in this matrix.

## Acceptance result

On 2026-07-29, the maintained checker passed all rows with zero VM/native
status, stdout, or stderr mismatches. During the audit, the array/object
fixtures were corrected to obey the hard-`any` rule using explicit narrowing;
the language boundary was not weakened. The object fixture also exposed that
`std.json.array()` creates a JSON handle rather than a VJ array, so the test was
corrected to use a VJ array for indexed-assignment coverage.
