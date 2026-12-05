# Void call boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

Void is absence of a language value. `src/ir/ir_builder.cpp` leaves call results unset for void signatures; checked C++ transfer/admission and `ComponentJobFrames` preserve the absent result instead of assigning a slot or scalar value. Native callbacks carry the result-presence boundary in `engine/cpp/include/vj/component_native_invocation.hpp`.

`tests/misc/testVoidTypeNativeContract.vj` covers an indirect `void` callback. The registered `native_pipeline_runs_void_type_callback_contract_in_vm_and_native` case checks source execution and native build/run in `tests/doctest/codegen/native_pipeline_test.cpp`; its build target is `test-doctest-codegen-native-pipeline` in `build/tests/doctest.zig`.

The former EnvironmentSet lifecycle and five-scheme checkpoint acquisitions are absent. They do not establish current host coverage or performance; this page makes no whole-product or throughput claim.
