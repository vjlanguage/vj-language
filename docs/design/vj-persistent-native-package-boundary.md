# Persistent Native Package Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-06 -->
> **Applicability:** Current design and owner map for checked-package native images. The implementation is target-specific; this record makes no whole-application or performance qualification.

## Design boundary

A checked package may carry an immutable native image whose relocation entries refer to checked-program operation and transfer indexes rather than process addresses. The image has its own format and emitter versions and is stored in the authenticated checked artifact. Current artifact format version is defined by `include/vj/checked_artifact_format.hpp`; image encoding and decoding live in `engine/cpp/include/vj/checked_program_artifact.hpp`.

`ComponentBaselineCode::emit_image` emits target-specific code and relocation metadata. `load_image` validates the emitter version and function catalog, resolves relocation targets against checked plans, and admits code through `DirectCodeMemory`. The AArch64 implementation is in `engine/cpp/src/component_baseline_code.cpp`; x86-64 has a separate implementation in `engine/cpp/src/component_baseline_x86.cpp`. Unsupported targets use `component_baseline_unavailable.cpp`.

The artifact writer currently emits an image for AOT packages. The reader can decode an image section whenever present, and `ComponentJobRuntime` loads a supplied image as the baseline owner or AOT tier; an incompatible image falls back to checked compilation. Ordinary source execution starts on typed-slot and promotes native code after feedback; it does not eagerly emit a complete image. Product-runner routing and package creation policy remain the authorities for which package kinds carry one.

## Focused coverage

The maintained `test-component-product` suite is registered in `build/runtime.zig` and includes `invalid_native_image_falls_back_to_checked_owner`, artifact round-trip cases, and product-session image execution paths in `tests/doctest/engine/component_product_session_test.cpp`. `component_baseline_cursor_test.cpp` provides target-gated image admission coverage. These sources and registrations identify current probes; they do not establish that every target-specific path or full application gate passed in a given build.
