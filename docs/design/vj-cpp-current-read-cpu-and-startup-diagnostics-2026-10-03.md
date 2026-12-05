# C++ read CPU and startup diagnostics (2026-10-03)

Historical diagnostic record. The raw CPU and startup acquisitions cited by the
former report are not present in this checkout, so its sample counts, category
shares, response metrics, and startup timings are not independently verifiable
here and are not current qualification.

Current profiling and execution owners are `engine/cpp/src/cpp_product_runner.cpp`,
the checked execution and native strategy headers under `engine/cpp/include/vj/`,
and the HTTP transport in `engine/cpp/src/http_transport.cpp`. The historical samples do not establish the cause of the Node CPU gap or a current
optimization target.

Use a retained acquisition and its exact product/workload identity before citing
performance. No result from the unavailable 2026-10-03 archive is carried forward
as current evidence.
