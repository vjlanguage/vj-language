# Lockfile creation result (2026-08-31)

Historical C++ package API map. `lockfile_create` returns `VJLockfileCreateResult` with value, error enum, and message in `include/vj/package.hpp`; implementation is in `src/package/package.cpp`. `package_lockfile_create` and `package_lockfile_create_result_classifies_invalid_arguments` in `tests/doctest/package/package_api_test.cpp` cover successful creation and invalid arena. Historical suite totals are not current acceptance evidence.
