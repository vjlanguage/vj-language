# AOT Product Catalog Result Record

This dated report compared five C++ policies and reported severe cold-start and end-RSS failures for the whole-program AOT workload. The cited evidence directory is absent from this checkout, so its ratios, gate counts, and acceptance statements are unverified historical claims and are removed.

Current source distinguishes an authenticated AOT package, which carries an immutable native catalog, from an ordinary package whose optimizing function versions are published from runtime feedback. The runtime selects the AOT package path explicitly. Owners: [execution tiers](../../engine/cpp/include/vj/component_execution_tiers.hpp) and [product runner](../../engine/cpp/src/cpp_product_runner.cpp).

This source map does not qualify cold AOT startup, end RSS, full application AOT coverage, or the reported 2026 workload failures. No current performance score is retained.
