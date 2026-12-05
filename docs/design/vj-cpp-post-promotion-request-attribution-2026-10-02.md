# Post-promotion request attribution (2026-10-02)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical diagnostic report. Its cited raw profile
> acquisition is unavailable in this checkout. Sampling counts and workload
> results are not current-source or current-performance evidence.

The October report described matched, instrumented VJ and Node public-read
workloads and traced root publication through the then-current typed-slot
interpreter. It distinguished host-call, direct-call, and async-spawn root
boundaries, and warned that inclusive samples and vector operations could not
be added as exclusive CPU costs. Those observations apply only to the captured
source and binaries.

The report recorded a staged direct-call migration from flattened roots to a
borrowed root-source descriptor. It identified callback compatibility and
async-spawn publication as remaining review items at that date. The detailed
source inventory and raw captures are unavailable, so neither those migration
states nor the reported sample counts are promoted to current facts.

## Current owner

Current product root, task, and scheduler behavior is owned by the checked
component execution and scheduler code, including
[`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp)
and its current frame/execution dependencies. Verify root-publication claims
against the current callback interface and fixtures. This historical report
makes no claim about present publication volume, CPU cost, or performance gain.
