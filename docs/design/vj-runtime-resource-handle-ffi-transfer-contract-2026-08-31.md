# VJ Runtime FFI ownership transfer contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This contract closes the FFI-boundary slice of P3-02 ownership transfer. It
extends the existing context RAII contract with the descriptor and borrowed
value rules; task, worker, and snapshot boundaries remain separate.

## Transfer rules

| Boundary value | Owner before boundary | Transfer or borrow rule |
|---|---|---|
| `FFIContext` | The C++ host or `FfiContextGuard` | `FfiContextGuard` owns one context and moving it transfers the sole destroy obligation. Its parent `VjVM*` is borrowed and does not become a context-owned VM. |
| Registered `FFIType` | Caller until `ffi_context_register_type` | Successful registration moves descriptor ownership to the context; `ffi_context_destroy` releases it. Failed registration leaves the caller responsible. |
| Registered `FFIFunction` | Caller until `ffi_context_register_global` | Successful registration moves binding ownership to the context; context destruction releases the binding. The function's separately created `FFISignature` remains caller-owned and must outlive calls. |
| `FFI_TYPE_VJ_VALUE` argument/result | VM/value owner | A `VjValue` word is borrowed for the duration of one foreign call. Marshalling copies the word but does not retain, root, or transfer the pointed-to VM object. The foreign function must not retain it. |

The FFI boundary therefore has one explicit owner transfer for context and
registered descriptors, and one explicit borrow for VJ values and function
signatures. A borrowed value cannot be used as an implicit release handle.

## Required evidence

`tests/unit/test_cpp20_runtime.cpp` moves `FfiContextGuard` and verifies that
the source is empty while the destination owns the context. The existing FFI
suite's context registration/destruction tests exercise descriptor cleanup;
`call_vj_value_identity` and `marshal_vj_value` prove the borrowed VJ-value
word round trip, while `reject_raw_struct_option_abi` remains the unsupported
descriptor negative path.

The focused native FFI suite and C++20 runtime suite are required evidence.
VM evidence is not applicable to this host FFI C ABI test owner; VM-facing FFI
calls use the same borrowed-value contract through the existing FFI bridge.

This contract does not retain raw VJ values in foreign code, transfer VM
ownership to a library, or make a bound function own its signature implicitly.
