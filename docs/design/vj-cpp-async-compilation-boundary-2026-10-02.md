# C++ async execution boundary

The checked component runtime represents suspension as a CFG terminator and
resumes execution through scheduler-owned frames. `ComponentExecutionTiers`
records async-continuation heat and can admit eligible trace regions; this does
not mean every async function is natively compiled. Host tasks and HTTP/database
services retain their own checked submission and completion boundaries.

Current owners include
`engine/cpp/include/vj/component_job_frames.hpp`,
`engine/cpp/include/vj/component_job_scheduler.hpp`,
`engine/cpp/include/vj/component_execution_tiers.hpp`, and
`engine/cpp/include/vj/component_host_executor.hpp`. Maintained tests exercise
await/resume/cancel, pending-timer closures, captured mutable cells across
suspension, and explicit HTTP optimized eligibility in
`tests/doctest/engine/component_product_session_test.cpp`.

These bounded tests do not establish complete native async coverage or
application parity. The former five-strategy operation censuses, CPU
attribution, product freezes, and benchmark tables depend on absent
`zig-out/performance` and evidence directories; they are removed. Compare
current async execution only with fresh retained builds and workload-specific
measurements.
