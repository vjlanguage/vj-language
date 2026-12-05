# C++ host loop ownership

`HostLoop` binds to its creating thread. Loop execution, service/source registration, wakeup timers, and teardown are owner-thread operations. `post` is the cross-thread completion boundary: producers append owned callbacks under a mutex and wake the loop; callbacks drain on the owner thread. Accepted work and attached services must retire before destruction. Callback failures are retained while other accepted callbacks drain, then rethrown after the run returns.

`HttpTransport` borrows the supplied worker `HostLoop`. In the HTTP worker topology, `run_http_workers` owns a control loop and each HTTP reactor thread owns a separate loop for its transport. These are distinct roles, not one process-wide loop.

Owners: [`host_loop.hpp`](../../engine/cpp/include/vj/host_loop.hpp), [`host_loop.cpp`](../../engine/cpp/src/host_loop.cpp), [`http_worker_supervisor.hpp`](../../engine/cpp/include/vj/http_worker_supervisor.hpp), and [`http_transport.cpp`](../../engine/cpp/src/http_transport.cpp).

The former libuv realm contract described a different backend and additional TCP/UDP/DNS resource registries that are not the current C++ `HostLoop` API. Those claims are retired; this page covers only the current host-loop ownership boundary.
