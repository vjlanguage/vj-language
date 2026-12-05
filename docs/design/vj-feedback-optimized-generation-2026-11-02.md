# Feedback-Driven Optimized Generations (2026-11-02)

Historical design record. The opening decision draft and development transcript
were superseded by the implemented candidate-generation path.

`ComponentJobPump` services candidate work at scheduler boundaries through
`ComponentJobRuntime::service_candidate_work`. Hot feedback starts background
derivation in `CheckedOptimizedGeneration`; the runtime verifies closure,
module, and host proofs before publishing to the scheduler. Existing checked
execution remains available when derivation or publication fails. Owners:

- `engine/cpp/include/vj/component_job_pump.hpp`
- `engine/cpp/include/vj/component_job_runtime.hpp`
- `engine/cpp/include/vj/checked_optimized_generation.hpp`
- `engine/cpp/include/vj/checked_source_program.hpp`
- `tests/doctest/engine/component_product_session_test.cpp`

Candidate generation is implemented and has published in a retained ARM64
Source/Program diagnostic. That run did not earn performance acceptance: its
frozen acquisition was rejected and candidate/control product intervals
crossed parity. See
`docs/plan/archive/optimization-p1-p7/vj-p1-p7-remaining-work-status-2026-11-22.md`
and `docs/plan/archive/optimization-p1-p7/vj-ga-optimization-quantitative-acceptance-2026-11-21.md`
for the dated disposition. Those results do not establish a performance gain
or a complete candidate peak-memory bound.
