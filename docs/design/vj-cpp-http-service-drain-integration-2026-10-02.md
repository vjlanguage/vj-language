# HTTP service drain integration

`ComponentHttpJobCoordinator` owns service drain and transport completion.
`begin_drain` stops admission and waits for `HttpTransport::drain`; standalone
execution connects SIGINT and SIGTERM to that path through `ProcessShutdown`.

Current source owners and regression coverage are listed in
`vj-cpp-http-transport-drain-component-2026-10-02.md`. The original idle and
slow-reader acquisition files are unavailable, so their historical pass counts
are not current qualification evidence.
