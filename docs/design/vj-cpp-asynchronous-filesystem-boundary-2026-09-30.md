# C++ asynchronous filesystem boundaries

The selected component host admits filesystem operations from checked host identities as `Task<bool>`. It copies path and byte inputs into native-owned requests, bounds request count and byte weight, runs filesystem work on worker threads, and publishes or rejects Tasks on the execution owner. Workers do not read or mutate managed values. Service cancellation and close join native work before owner state is released.

There are two related implementations with different scope:

- [`FilesystemTaskService`](../../engine/cpp/include/vj/filesystem_task_service.hpp) is the standalone `HostLoop`/`ValueStore` adapter. It maps seven basic filesystem identities to `Task<bool>`.
- [`ComponentFilesystemService`](../../engine/cpp/include/vj/component_filesystem_service.hpp), constructed by [`ComponentHostExecutor`](../../engine/cpp/include/vj/component_host_executor.hpp), serves the selected component runtime. Its checked bindings include basic file operations plus scoped locks and commit operations; its ownership records coordinate task scopes and file locks.

Shared native operations are in [`native_filesystem.hpp`](../../engine/cpp/include/vj/native_filesystem.hpp). Queue and detached completion ownership are in [`filesystem_worker_queue.hpp`](../../engine/cpp/include/vj/filesystem_worker_queue.hpp). The component service lifecycle is probed in [`component_host_services_test.cpp`](../../tests/doctest/engine/component_host_services_test.cpp), including scope cancellation/replacement, active writes, close, binary payload preservation, terminal Task state, and native join. Native operation behavior is covered by [`native_filesystem_test.cpp`](../../tests/doctest/engine/native_filesystem_test.cpp).

These component probes do not qualify a complete VJBlog media-handler migration or whole-application performance. The historical VJBlog blocker and A–E qualification narrative in this record refer to unavailable October 2026 acquisitions and are not current evidence. Verify application support from the checked source graph and selected product route before claiming it.
