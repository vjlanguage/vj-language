# Generation-Owned Tier Dispatch

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->
Implementation record for generation-owned tier dispatch. This record does not
claim a matched performance improvement.

## Runtime boundary

`ComponentExecutionTiers` owns the checked-program generation and retains its
published native catalogs and trace plans. Frames and scheduler jobs pin the
owner while using raw dispatch pointers. Compilation runs outside the
publication mutex; publication checks retirement under that mutex and retains
new catalogs or traces before publishing their raw pointers. JIT versions are
published into the already retained catalog.

Retirement uses the same mutex, disables dispatch, and leaves retained objects
alive with the owner. The destructor retires the generation and waits for its
baseline, JIT, and trace compiler tasks before destroying owner state. A missing
or retired tier continues through the checked execution path at its admitted
cursor.

## Regression coverage

[`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp)
covers retired-generation leases, completion of an admitted old-generation
request, draining in-flight baseline publication, retry after background tier
allocation failure, and trace dispatch at the current cursor. These controls do
not establish a performance gain.
