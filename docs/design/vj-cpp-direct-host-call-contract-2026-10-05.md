# Checked direct host-call boundary

<!-- VJ-DOC-SCOPE: current source map; reviewed 2026-12-06 -->

Direct `CallHost` carries admitted module/operation identity and arguments; its
reserved target field is zero. First-class host callables remain values and
use `CallIndirect`. Admission authenticates host membership, arguments and
completion shape before publication. Runtime dispatch uses the admitted
operation binding; indirect dispatch resolves the callable value.

Owners:

- `engine/cpp/include/vj/checked_cfg_program_admission.hpp`
- `engine/cpp/include/vj/checked_cfg_host_admission.hpp`
- `engine/cpp/include/vj/component_host_executor.hpp`
- `engine/cpp/include/vj/component_job_scheduler.hpp`
- `tests/doctest/engine/component_product_session_test.cpp`
- `tests/doctest/engine/component_root_liveness_test.cpp`

The October five-strategy producer and benchmark migration plan is obsolete.
This source map establishes the checked C++ contract only; it makes no
cross-strategy, artifact, or performance qualification claim.
