# C++ call target index result

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

This October 2026 controlled public-read comparison reported a small workload-specific startup change after replacing linear async-target lookup with a compilation-owned function index. Its raw acquisition, binary identities, and reproduction script are unavailable in this checkout. Treat the reported figures as historical and do not use them as current policy, performance, or acceptance evidence.

Current function identity lookup is owned by [`CheckedLinkedProgram`](../../engine/cpp/include/vj/checked_linked_program.hpp), which publishes forward and reverse identity/index maps before freezing. Current checked call-site publication and scheduler dispatch belong to [`CheckedComponentProgram`](../../engine/cpp/include/vj/checked_component_program.hpp) and [`ComponentJobScheduler`](../../engine/cpp/include/vj/component_job_scheduler.hpp).
