# C++ cancellation ownership

## Current boundary

The public [`std.task` API](../reference/vj-task-api.md) has two cancellation
mechanisms. `task.cancel` cancels pending task work; it does not interrupt a
callable that has started. Independent cancellation tokens can be cancelled
while work is running, but only an API that consumes the token can cooperate.
The HTTP API has token-aware cancellation for GET, POST, custom-method and
status requests, exercised in VM and native process fixtures.

The component scheduler has an internal cancellation transition for a job's
shared execution scope. It drains owned frames and cleanup before retiring the
scope. HTTP abort calls this transition for its request scope and cancels the
request's task notification. The scheduler operation is not exposed as general
source-language task cancellation.

`CancellationDomains` is a standalone registry implementation with an isolated
unit test. It is not wired into the component scheduler's current job scopes.

| Boundary | Current owner | Limit |
| --- | --- | --- |
| Pending task cancellation and independent tokens | [`stdlib/std/task.vj`](../../stdlib/std/task.vj) (unavailable), Task runtime and [`vj-task-api.md`](../reference/vj-task-api.md) | A token affects only operations that consume it; `task.cancel` does not stop running VJ code |
| Job and shared-scope cancellation | [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp) | Internal scheduler API; not a general source-level structured scope |
| HTTP request abort | [`component_http_job_coordinator.hpp`](../../engine/cpp/include/vj/component_http_job_coordinator.hpp) | Cancels the request execution scope; does not define cancellation for unrelated native work |
| Cancellation domain registry | [`cancellation_domains.hpp`](../../engine/cpp/include/vj/cancellation_domains.hpp), [`cancellation_domains_test.cpp`](../../tests/doctest/engine/cancellation_domains_test.cpp) | Standalone registry coverage; no current product session-root integration |
| Standalone SIGTERM drain | [`process_shutdown.hpp`](../../engine/cpp/include/vj/process_shutdown.hpp) | Installed by HTTP owners; non-HTTP task and database work has no uniform signal-driven root cancellation |

## Design boundary

The remaining design decision is how a source-owned cancellation scope relates
to task ownership, token observation, HTTP requests and accepted native work.
Keep the owner explicit: awaiting a task observes its result and does not grant
authority over its producer. Cancellation request, task settlement, native
operation retirement and resource release are separate transitions. An
accepted blocking operation retains its inputs and completion route until it
retires; cancellation does not claim immediate interruption or undo a committed
effect.

Standalone shutdown must cover HTTP and non-HTTP work under one owner, stop new
admission, and drain accepted operations before releasing their resources.
Embedding callers retain explicit process-signal policy. Do not infer that a
closed socket or terminal task handle proves native cleanup has finished.

## Source and test owners

- Task functions: [`task.vj`](../../stdlib/std/task.vj) (unavailable)
- HTTP cancellation cases: [`testNetHttpGetResultCancellation.vj`](../../tests/misc/testNetHttpGetResultCancellation.vj), [`testNetHttpGetResultInFlightCancellation.vj`](../../tests/misc/testNetHttpGetResultInFlightCancellation.vj), [`testNetHttpPostResultInFlightCancellation.vj`](../../tests/misc/testNetHttpPostResultInFlightCancellation.vj), [`testNetHttpRequestResultInFlightCancellation.vj`](../../tests/misc/testNetHttpRequestResultInFlightCancellation.vj), and [`testNetHttpStatusResultInFlightCancellation.vj`](../../tests/misc/testNetHttpStatusResultInFlightCancellation.vj); the VM/native runner is [`check_vj_libuv_http_client_result.py`](../../scripts/checks/runtime/check_vj_libuv_http_client_result.py)
- Scheduler scope transition: [`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp)
- HTTP abort transition: [`component_http_job_coordinator.hpp`](../../engine/cpp/include/vj/component_http_job_coordinator.hpp)
- Registry behavior: [`cancellation_domains_test.cpp`](../../tests/doctest/engine/cancellation_domains_test.cpp)
- Signal owner: [`process_shutdown.hpp`](../../engine/cpp/include/vj/process_shutdown.hpp)

These owners establish the listed component boundaries. They do not establish
general structured cancellation across source tasks, all native services, or
ordinary source, artifact and installed modes.
