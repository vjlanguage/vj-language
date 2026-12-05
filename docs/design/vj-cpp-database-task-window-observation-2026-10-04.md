# C++ database task timeline

The optional database task timeline is implemented by
`DatabaseTaskTimeline` in `engine/cpp/include/vj/database_task_timeline.hpp`.
Set `VJ_CPP_DATABASE_TASK_TIMELINE_FILE` to enable it; set
`VJ_CPP_DATABASE_TASK_TIMELINE_MODE=windows` for bounded window summaries.
The default and explicit `full` mode retain the job ledger. Current full and
window output schemas are 5 and 6 respectively.

`DatabaseTaskWindowCollector` in
`engine/cpp/include/vj/database_task_window_collector.hpp` stores detached rows
in a configured, fixed array of up to 4,096 windows. It groups rows by
settlement-end time and records lifecycle counts plus seven phase statistics.
Rows outside the configured horizon contribute to global counts and mark the
window summary incomplete. The collector has no task, worker, lease, or runtime
ownership.

The implementation boundary is covered by
`tests/doctest/engine/database_task_window_collector_test.cpp`; integration and
serialization behavior is owned by `DatabaseTaskTimeline`. Historical capture
results and qualification plans from the original note have no current
acceptance status.
