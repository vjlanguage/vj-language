# VJ Runtime `Option` / `Result` FFI contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

This slice defines the foreign-function boundary for values of the canonical
generic `Option<T>` and `Result<T,E>` enums. It does not define a C struct ABI
for either enum and does not add aliases or compatibility shims.

## Canonical boundary type

`FFI_TYPE_VJ_VALUE` is the only FFI type for passing a VJ value through a
foreign call. Its signature spelling is `vj_value`. The ABI payload is exactly
one `VjValue` word, preserving the NaN-box tag and payload. Consequently, a
variant object keeps its enum type identity, discriminant, and payload object
identity when it crosses the call boundary.

The value is borrowed for the duration of the foreign call. Foreign code must
not retain the `VjValue`, its object address, or any nested VJ pointer after the
call, across a GC boundary, after VM destruction, or on a foreign thread. This
type does not transfer ownership and does not pin or root a value. Hosts that
need longer lifetime must use the documented VM root/pin APIs.

## Failure boundary

The direct dispatcher supports only explicitly declared `vj_value` signatures.
An `Option` or `Result` represented as a raw C struct, flattened discriminant,
or guessed integer ABI is unsupported and returns `FFI_ERROR_NOT_SUPPORTED`.
Unsupported signatures and variadic calls remain fail-closed. No foreign C++
exception may cross the ABI.

## Evidence

- `tests/runtime/test_ffi.cpp` verifies the built-in descriptor, canonical
  `vj_value(vj_value)` signature parsing, bidirectional bit-preserving
  marshalling, direct identity-call object preservation, and rejection of raw
  struct marshalling.
- `tests/misc/testStdResultSerializationContract.vj` and
  `tests/misc/testStdResultSerializationInvalid.vj` continue to pass through
  both VM and native paths, proving that the canonical variant values being
  transported are the same representation exercised by the runtime JSON
  boundary.
