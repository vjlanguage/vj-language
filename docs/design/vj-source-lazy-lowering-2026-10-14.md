# Source function body lowering

C++ source execution completes semantic checking and checked-instance/body
fact discovery before executable admission. `CheckedSourceProgram::lower_impl`
publishes named function and lambda descriptors with lazy CFG bodies; the
source-owned provider materializes a body when its execution plan is requested.
Global initializer CFGs are built during source publication. This defers
executable lowering, not semantic validation or import discovery.

The source generation retains the lowering context and checked owners. Deferred
publication validates complete bodies and their value/local type roots before
making them visible. The component owner shares concurrent requests through its
per-function provider/job path and retires generation-owned deferred work with
its owner. Artifact encoding consumes materialized executable body owners.

Owners: `engine/cpp/include/vj/checked_source_program.hpp`,
`checked_component_program.hpp`, `checked_executable_body_jobs.hpp`, and
`component_job_frames.hpp`.

Registered fixtures include `native_baseline_lazy_entry_publication_is_thread_safe`,
`lazy_lambda_publishes_its_environment_prefix`,
`generic_lazy_lambda_environment_prefix`,
`candidate_source_deferred_jobs_track_and_release_owners`,
`deferred_lowering_concurrent_recovery`, and
`deferred_lowering_allocation_failure_is_retryable`. They cover selected
publication, owner lifetime, type-prefix, concurrent recovery and allocation
failure cases; they do not establish startup or runtime performance.

The previous staged design and migration lists are superseded by this
implementation. No source-cold performance result is claimed here.
