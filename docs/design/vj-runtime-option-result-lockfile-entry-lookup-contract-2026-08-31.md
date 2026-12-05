# Lockfile entry-lookup result (2026-08-31)

Historical C++ package API map. `lockfile_get_entry` returns `VJLockfileEntryLookupResult` with distinct `INVALID_ARGUMENT` and `NOT_FOUND` states in `include/vj/package.hpp`; implementation is in `src/package/package.cpp`. `package_lockfile_add_entry` and `package_lockfile_get_entry_result_classifies_failures` in `tests/doctest/package/package_api_test.cpp` cover a hit, missing entry, null lockfile, and empty name.
