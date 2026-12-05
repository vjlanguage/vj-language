# C++ execution census and replacement boundary

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 execution census recorded interpreted instruction counts for a fixed public-read workload and proposed follow-up cost attribution. Its raw census dumps, binary identities, and verifier are unavailable in this checkout. Instruction counts are not CPU shares or current runtime behavior.

The checked source path and runtime owners have moved. Current checked source publication is in [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp), checked CFG execution in [`checked_component_program.hpp`](../../engine/cpp/include/vj/checked_component_program.hpp), and request scheduling in [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp). Reacquire current profiles before using old work counts to select an optimization.
