# C++ checked body and call admission

The checked program admits call sites through `CheckedComponentProgram::ensure_call_site`; component execution paths request that admission before dispatch. Current owners: [`checked_component_program.hpp`](../../engine/cpp/include/vj/checked_component_program.hpp), [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp), and [`component_baseline_code.cpp`](../../engine/cpp/src/component_baseline_code.cpp). Focused call-site and malformed-input cases live in [`checked_component_program_test.cpp`](../../tests/doctest/engine/checked_component_program_test.cpp) and [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

The 2026-10-03 migration and qualification records are historical. Their linked acquisition directory is unavailable; no current performance or full-product qualification is claimed here.
