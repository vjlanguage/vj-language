# Checked C++ call boundaries

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

Admitted `CALL_DIRECT` sites carry a frozen target and checked signature. `ComponentJobFrames` enters an eligible synchronous native callee through `run_native_direct_call`; ineligible or unavailable targets retain the managed checked-frame path. Async direct calls stay under Task/scheduler ownership. `CALL_INDIRECT` resolves through the checked callable/closure boundary. The native callback ABI is declared by `ComponentNativeFrame` in `engine/cpp/include/vj/component_native_invocation.hpp` and emitted by `engine/cpp/src/component_baseline_code.cpp`.

Call-site admission and scheduling are owned by `engine/cpp/include/vj/checked_storage_unit.hpp`, `engine/cpp/include/vj/component_job_scheduler.hpp`, and `engine/cpp/include/vj/component_job_frames.hpp`. Product regressions in `tests/doctest/engine/component_product_session_test.cpp` include checked native callee admission, borrowed reference arguments, shared call budget, and partial-cursor continuation; the maintained target is `test-component-product` in `build/runtime.zig`.

The document's 2026 D14K and sampled CPU acquisitions are unavailable. Their reported ratios and attribution do not qualify current source; this source map makes no performance claim.
