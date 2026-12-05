# C++ spawn root-source ownership (2026-10-03)

The C++ runtime represents borrowed roots with `RootSource`, a synchronous
enumeration chain. The scheduler and collector consume this descriptor directly;
callers must keep its context alive through enumeration. Root materialization is
available for boundaries that need owned storage. See
[`root_source.hpp`](../../engine/cpp/include/vj/root_source.hpp),
[`component_job_scheduler.hpp`](../../engine/cpp/include/vj/component_job_scheduler.hpp),
and [`component_collection.hpp`](../../engine/cpp/include/vj/component_collection.hpp).

The October 2026 report described a spawn callback ABI migration and bounded
performance qualification. Its acquisition directory is absent from this
checkout, so callback trial details and reported measurements are not retained
as independently verified results. Focused root-source behavior is covered by
[`value_store_test.cpp`](../../engine/cpp/tests/value_store_test.cpp); that test
does not establish the historical workload results or whole-product acceptance.
