# Lockfile entry-add result (2026-08-31)

Historical C++ package API map. `lockfile_add_entry` returns `VJLockfileEntryAddResult` in `include/vj/package.hpp`; implementation is in `src/package/package.cpp`. `package_lockfile_add_entry` and `package_lockfile_add_entry_result_classifies_invalid_arguments` in `tests/doctest/package/package_api_test.cpp` cover append and invalid arguments. Allocation-failure coverage is not claimed.
