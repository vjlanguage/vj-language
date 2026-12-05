# Package version Result API

Historical Result-boundary changes are represented by the current public declarations in [`include/vj/package.hpp`](../../include/vj/package.hpp), implementation in [`src/package/package.cpp`](../../src/package/package.cpp), and focused package tests in [`tests/doctest/package/package_api_test.cpp`](../../tests/doctest/package/package_api_test.cpp), registered by [`build/tests/doctest.zig`](../../build/tests/doctest.zig) as `test-package`.

The API covers version parse/format and version-constraint parse/format results, including typed error categories and arena-owned formatted strings. The cited 2026-08-31 test counts are historical receipts; current behavior is owned by the declarations, implementation and tests above.
