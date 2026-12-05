# C++ product shutdown ownership

The standalone product owns SIGINT/SIGTERM handling through
`ProcessShutdown`; embedders do not install handlers by default. On POSIX the
signal handler writes to a nonblocking pipe, a reader thread wakes `HostLoop`,
and the loop owner requests HTTP drain. On Windows, constructing this owner
reports that graceful signal shutdown is unimplemented.

`HttpTransport::drain` stops new admission and completes only after tracked
connections retire. The component HTTP coordinator connects standalone signal
requests to that drain. Whole-application close remains an abort/teardown path;
it is not the graceful-drain contract. The owning code is
`engine/cpp/include/vj/process_shutdown.hpp`,
`engine/cpp/src/http_transport.cpp`, and
`engine/cpp/include/vj/component_http_job_coordinator.hpp`.

Maintained tests cover a signal-triggered drain preserving an admitted
response (`tests/doctest/engine/http_transport_test.cpp`), component HTTP
handoff after drain, and the ordinary-command database cleanup continuation
(`tests/integration/test_cpp_signal_database_drain.py`). These establish the
specific exercised paths, not every process shutdown or failure mode.

The older five-strategy lifecycle totals, Debug timings, and per-binary
identities cited in the 2026 rollout are not reproducible from the linked raw
evidence in this checkout. They are removed here. Current tests do not establish
Windows graceful shutdown, cleanup-failure behavior, native-query-start
synchronization, or broad application parity. No performance result is
claimed.
