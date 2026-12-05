# Startup trace lifecycle boundary

Standalone component sessions omit the `cpp.component-scheduler-drive`
duration because the drive includes the server event loop. Short-lived sessions
retain that phase. The runner emits `vm.execute.begin/end`; the listener emits
`listener.ready`, and the startup trace owner brackets the process with
`startup.begin/end`.

Owners: `engine/cpp/src/cpp_product_runner.cpp`,
`engine/cpp/src/http_transport.cpp`, `src/runtime/native_startup_trace.cpp`,
and `src/runtime/startup_trace.cpp`. The opt-in lifecycle verifier is
`scripts/checks/stages/check_vj_startup_trace.py`. These phase durations
describe instrumented lifecycle boundaries; they are not a performance
acceptance result.
