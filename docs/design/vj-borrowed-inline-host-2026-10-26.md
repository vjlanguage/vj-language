# Inline host dispatch for native activations

The selected native machine callback routes checked `Boundary` operations through `ComponentJobFrames::execute_native_inline_host`; rooted and borrowed activations therefore use one inline host owner. Operation identity and the active cursor are checked before dispatch. Unsupported work remains uncommitted for scheduler handoff; completion commits the existing host effect once.

Owners: `engine/cpp/include/vj/component_job_frames.hpp` and `engine/cpp/include/vj/component_inline_host.hpp`. The registered acceptance fixtures are `borrowed_host_boundary_uses_one_owned_effect` and `borrowed_host_decline_failure_and_exception_keep_one_owner` in `tests/doctest/engine/component_product_session_test.cpp`. The former producer measurements and Blog counts are not current performance evidence.
