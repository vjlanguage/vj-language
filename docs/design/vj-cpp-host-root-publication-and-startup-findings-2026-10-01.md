# C++ scheduler roots and startup findings (2026-10-01)

Historical diagnostic record. The raw host-root and startup acquisition cited
by the former report is absent from this checkout. Its sample counts, memory
observations, response ratios, and startup timings are not independently
verifiable here and are not current qualification.

Current checked-component root ownership flows through scheduler-provided
`RootSource` chains and collector entry points. See
[`root_source.hpp`](../../engine/cpp/include/vj/root_source.hpp),
[`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp),
[`component_collection.hpp`](../../engine/cpp/include/vj/component_collection.hpp),
and [`component_job_pump.hpp`](../../engine/cpp/include/vj/component_job_pump.hpp).
The focused scheduler/collection tests establish those API boundaries; they do
not reproduce the unavailable October performance or startup data.
