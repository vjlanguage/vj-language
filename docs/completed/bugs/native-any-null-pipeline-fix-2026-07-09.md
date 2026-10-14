# Native `any`/`null` Crash and `test-native-pipeline` Build-Graph Fix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## Date
2026-07-09

## Summary

This fix closed two related native-codegen regressions:

1. Native executables could crash or recurse unexpectedly when `_call_fn(...)` received
   a `null`, non-callable, or other `any`-typed value through the LLVM/native path.
2. `zig build test-native-pipeline` did not link the full LL(*) parser support set, so the
   test target failed before it could exercise the real pipeline.

After the fix:

- `zig build` passes
- `zig build test-native-pipeline` passes
- native `vjblog` builds no longer crash on startup due to this regression

## User-Visible Symptoms

### 1. Native runtime crash in real product path

`$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit exe -o /tmp/vjblog_native.out` succeeded, but the
resulting executable could crash at runtime instead of reporting a dispatch failure cleanly.

Observed failure modes included:

- segmentation fault during native startup
- recursive dispatch / stack overflow behavior around `_call_fn(null, ...)`
- incorrect handling of `any` values crossing runtime builtin boundaries

### 2. `test-native-pipeline` was not actually runnable

`zig build test-native-pipeline` still had a separate build-graph failure and reported missing
LL(*) symbols such as:

- `_llstar_parse_program`
- `_llstar_parser_create_with_preprocessor`
- `_memo_lookup`
- `_parse_state_create`

This was a target wiring issue, not the same root cause as the native runtime crash.

## Root Cause

## A. `null` literal was lowered as `undef`, not as a real null value

The deepest bug was in IR construction:

- `EXPR_NULL` was translated as `ir_value_create_undef(IR_TYPE_PTR)`
- native LLVM lowering then propagated that `undef`
- `_call_fn(null, ...)` therefore received an undefined first argument instead of a boxed VJ null

That made the native dispatch path nondeterministic. In the failing LLVM IR, the call site looked
like this shape:

```llvm
call i1 (i64, i64, ...) @vj_call_fn(i64 undef, ...)
```

That is not a valid representation for VJ null.

## B. `any` boxing/unboxing around runtime calls was incomplete

The LLVM backend had several gaps around `IR_TYPE_ANY`:

- some call arguments were compared by LLVM type too early, so `any` boxing was skipped
- `_call_fn` first-argument lowering used raw `i64` packing instead of boxed-`any` packing
- typed runtime calls receiving `any` values were not consistently unboxed
- returning `any` from native functions was not consistently boxed on the return path
- null pointers converted to `any` could become raw zero / pointer-style payloads instead of boxed null

These gaps were enough to make string, callback, and dispatch flows unstable.

## C. `test-native-pipeline` target did not include full LL(*) dependencies

The native pipeline test target included some parser pieces, but not the complete LL(*) support
surface. That meant the target itself could not link once the pipeline exercised LL(*) entrypoints.

## Fixes Implemented

## 1. Introduced a real IR pointer constant for null

Added `ir_value_create_const_ptr(void*)` and changed `EXPR_NULL` translation to produce a real
constant null pointer instead of `undef`.

Files:

- [include/vj/ir.hpp](../../../include/vj/ir.hpp)
- [src/ir/ir.cpp](../../../src/ir/ir.cpp)
- [src/ir/ir_builder.cpp](../../../src/ir/ir_builder.cpp)

Effect:

- LLVM IR now lowers `_call_fn(null, ...)` with a stable boxed-null payload
- native runtime sees a real null-like VJ value, not undefined bits

## 2. Completed native `any` boxing and unboxing paths

Extended LLVM lowering so `IR_TYPE_ANY` behaves correctly across:

- call arguments
- runtime builtin calls
- returns
- casts / copies / PHI incoming values
- direct `_call_fn` lowering

Key changes included:

- handling `target_type == IR_TYPE_ANY` before LLVM-type equality short-circuits
- unboxing `any` to string / int / float / bool when native typed runtime APIs need it
- boxing native return values when function return type is `any`
- boxing `_call_fn`'s callable argument as `any`
- preserving null semantics when pointer-like values are packed into `any`

Files:

- [src/codegen/llvm_backend.cpp](../../../src/codegen/llvm_backend.cpp)
- [src/runtime/vj_native_runtime.hpp](../../../src/runtime/vj_native_runtime.hpp)
- [src/runtime/vj_native_runtime.cpp](../../../src/runtime/vj_native_runtime.cpp)

## 3. Added runtime unbox helpers used by the LLVM backend

Added helper entrypoints for:

- `vj_unbox_string_value`
- `vj_unbox_int_value`
- `vj_unbox_float_value`
- `vj_unbox_bool_value`

These provide an explicit and centralized bridge from boxed VJ `any` values to native ABI values.

## 4. Fixed lambda symbol collisions in native pipeline tests

Native pipeline test artifacts and `libvj_stdlib_native.o` could define identical synthesized
lambda symbol names such as `__lambda_0`, causing duplicate symbol linker failures.

The fix prefixed lambda names with a module-derived hash so generated symbols are stable but no
longer collide across separately compiled units.

File:

- [src/ir/ir_builder.cpp](../../../src/ir/ir_builder.cpp)

## 5. Fixed `test-native-pipeline` build graph

Updated the Zig target to link the full LL(*) parser dependency set, including parser support and
LL(*) grammar sources.

File:

- [build.zig](../../../build.zig)

Specifically:

- enabled full LL(*) parser support in `addCompilerCoreParser(...)`
- added `addCompilerCoreLlstarGrammar(...)` to the test target

## 6. Refreshed native pipeline regression coverage

The native pipeline test suite was updated to cover the repaired paths, including:

- object-like / function-like `any` runtime flows
- typed runtime unboxing from `any`
- direct dispatch callback behavior
- non-callable dispatch failure
- null dispatch failure
- native CLI product-path compilation within the tests

File:

- [tests/codegen/test_native_pipeline.cpp](../../../tests/codegen/test_native_pipeline.cpp)

## Verification

The following commands were rerun after the fix:

```bash
zig build
zig build test-native-pipeline
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/testConfigBootstrap.vj --emit exe -o /tmp/vjblog_test_config_native.out
VJBLOG_ROOT=/Users/linkworld01/lab/vj/vjblog /tmp/vjblog_test_config_native.out
$VJ_ARTIFACT_ROOT/bin/vj build vjblog/app.vj --emit exe -o /tmp/vjblog_native.out
VJBLOG_ROOT=/Users/linkworld01/lab/vj/vjblog VJ_ENV=development /tmp/vjblog_native.out
```

Observed results:

- `zig build` passed
- `zig build test-native-pipeline` passed with 27/27 tests
- `test_config_bootstrap` completed with `Schema bootstrap SUCCESS!`
- native `vjblog/app.vj` started successfully and reached:
  - `Listening on http://localhost:3101`
  - `Server listening at http://0.0.0.0:3101`

## Why This Matters

This was not just a test-only cleanup.

The bug sat on a real product path:

- parser / semantic / IR output was valid enough to compile
- native LLVM lowering emitted invalid `any`/`null` behavior
- runtime dispatch then crashed instead of producing a normal VJ-level failure

Fixing the root cause in IR and LLVM lowering makes the native pipeline more trustworthy for:

- direct dispatch helpers
- callback-heavy stdlib / Express flows
- native `any`-based builtin contracts
- end-to-end `vj build --emit exe`

## Follow-Up Notes

1. `test-native-pipeline` is now a real verification target again, not just a broken build step.
2. When debugging native dispatch failures, inspect the LLVM IR for boxed-null / boxed-any shapes
   before assuming the runtime layer is at fault.
3. If a native executable behaves differently from parser/unit tests, verify the exact installed
   `$VJ_ARTIFACT_ROOT/bin/vj` binary is current before trusting the smoke result.
