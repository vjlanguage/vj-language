# VJ Runtime `Option` / `Result` representation contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-08-31
**Owner task:** `VJ-RUNTIME-SUPERSET-P3-01` representation slice
**Status:** Representation defined; construction/matching policy, propagation,
serialization, FFI, async behavior, ignored-result diagnostics, and boundary
migration remain open P3-01 slices.

## Canonical source representation

`std.result` owns the canonical source declarations. They are ordinary VJ
generic enums, so the compiler's existing enum declaration, applied-generic
type, discriminant, and tuple-payload paths are the single representation:

```vj
export enum Option<T> {
    None,
    Some(T)
}

export enum Result<T, E> {
    Ok(T),
    Err(E)
}
```

The discriminants are declaration order and are therefore stable within this
contract: `Option::None = 0`, `Option::Some = 1`, `Result::Ok = 0`, and
`Result::Err = 1`. `None` has no payload. Every other variant has exactly one
typed tuple payload; no object alias, nullable alias, helper function, or
compatibility constructor is part of the representation.

The type parameters are invariant at this slice's boundary. `Option<T>` carries
one `T`; `Result<T,E>` carries either one `T` or one `E`. The applied owner type
must remain available to semantic checking, VM pattern matching, native
lowering, and later serialization/FFI/async ownership work.

## Acceptance evidence for this slice

- `tests/misc/testStdResultRepresentationContract.vj` constructs and matches
  `None`, `Some`, `Ok`, and `Err` through the installed `std.result` module.
- `tests/misc/testStdResultRepresentationInvalid.vj` is a negative fixture:
  `Result<int,string>::Ok` rejects a string payload.
- The same positive fixture is run by the VM and native pipeline. The negative
  fixture is rejected by the compiler before an executable is produced.

This evidence proves only the canonical representation and its typed generic
payload boundary. It does not credit the remaining P3-01 behavior bullets.
