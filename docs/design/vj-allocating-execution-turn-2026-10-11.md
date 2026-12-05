# Allocating execution turn boundary

The ordinary product pump calls `ComponentJobScheduler::advance_with_effect`; the scheduler owns the active job transition and `ComponentJobFrames` owns lexical frame state. Allocation checkpoints can request collection and retry the pending operation. The product quantum is defined by `ComponentJobRuntime::product_quantum`. Owners: [`component_job_pump.hpp`](../../engine/cpp/include/vj/component_job_pump.hpp), [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp), [`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp), and [`component_job_runtime.hpp`](../../engine/cpp/include/vj/component_job_runtime.hpp).

The former implementation sequence and Blog operation counts described the 2026-10-11 migration and are historical. No current performance comparison is established by this record.
