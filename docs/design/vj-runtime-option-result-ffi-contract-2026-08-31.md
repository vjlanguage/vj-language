# `Option`/`Result` FFI boundary (2026-08-31)

Historical owner map. `FFI_TYPE_VJ_VALUE` is a borrowed `VjValue` word for the duration of the call, as declared in `include/vj/ffi.hpp` and marshalled in `src/runtime/ffi.cpp`. Enum values use this typed boundary; raw struct marshalling is unsupported. `tests/doctest/runtime/test_ffi.cpp` covers signature parsing, identity marshalling, and raw-struct rejection. This record does not claim that a foreign host may retain VJ values or pointers.
