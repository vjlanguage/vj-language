# Job-owned frame storage (2026-10-10)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Dated allocation investigation. Its profile acquisitions are
> unavailable in this checkout. Historical counts and CPU ratios are not current
> workload evidence.

## Current owner

[`component_job_frames.hpp`](../../engine/cpp/include/vj/component_job_frames.hpp)
owns frame/control metadata, root maps, execution cursors, and two storage arenas:
one for synchronous frame words and one for suspended continuation words.
[`component_job_storage.hpp`](../../engine/cpp/include/vj/component_job_storage.hpp)
implements stable segmented word storage with job identity, generation-checked
handles, owner-thread checks, and bounded capacity. The storage layer does not
own semantic roots or execution cursors; those remain in `ComponentJobFrames`.
This is implemented frame storage, not evidence that the full proposed stack
redesign or allocation goal is complete.

The registered `test-component-job-frames` fixture is
[`component_job_frames_test.cpp`](../../tests/doctest/engine/component_job_frames_test.cpp),
registered in [`build/runtime.zig`](../../build/runtime.zig). It covers frame
reuse, transfer, growth failure, and root ownership boundaries. This audit did
not run that fixture.

## Historical evidence

The October investigation rejected a synchronous capability intervention that
reported 4.99% higher source CPU and 5.78% higher artifact CPU. Later diagnostic
records attributed 58.36% of covered allocation requests and about 85.8% of
covered requested bytes to selected frame/call/activation scopes. Those figures
were explicitly scoped, instrumented observations, not exclusive steady-state
costs. The named source and allocator acquisitions are unavailable under
`docs/plan/evidence/managed-stack-source-audit-*` and
`docs/plan/evidence/allocation-runtime-diagnostic-*`; preserve the values only
as attributed historical claims.

The page proposed further workload attribution before choosing a broader stack
redesign. Its implementation order, temporary instrumentation steps, and
profile-specific measurements are not current instructions.
