# Runtime debugger metadata

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical runtime reference.

The program-facing frame and capture queries are declared in
[`std.reflect`](../../stdlib/std/reflect.vj) (unavailable) and read the active native
introspection frames in `src/runtime/vj_native_runtime.cpp`. Frame depth zero
is the current VJ frame. A frame resolves to a canonical `FunctionId`; its
artifact identity is queried separately from function metadata, not stored on
the frame. Frame, local, and capture queries return empty or zero when the
requested metadata is unavailable.

The full-profile behavior fixture is
[`testReflectFullMetadata.vj`](../../tests/misc/testReflectFullMetadata.vj);
the L0 fixture checks that frame metadata is absent without full-profile data.
