# Borrowed native host boundary

Rooted and borrowed native callbacks share `ComponentJobFrames::execute_native_inline_host` in `engine/cpp/include/vj/component_job_frames.hpp`. The helper authenticates the checked body, instruction, operation plan, frame, and value layout before invoking the existing inline host owner. A completed effect is recorded once; an unsupported operation leaves the checked cursor uncommitted for scheduler handoff.

`tests/doctest/engine/component_product_session_test.cpp` covers an accepted host effect, decline/failure/exception handling, and managed results surviving collection. These fixtures establish the C++ runtime boundary. The October Blog diagnostic acquisition cited by the original report is absent, so its historical counts and performance attribution are not current evidence.
