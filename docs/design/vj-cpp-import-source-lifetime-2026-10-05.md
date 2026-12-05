# C++ imported source lifetime

Module-loader source ownership is implemented in `src/module/module.cpp`.
`module_loader_destroy_source_objects` destroys registered analyzers before
`module_loader_release_source_storage` retires module arenas. Source analyzers
use `ParserSessionGuard`, and checked-source owners retain the loader lifetime.

The maintained product-session regression covers imported source lifetime,
cache replacement, parse and semantic failures, and retained checked-source
references in `tests/doctest/engine/component_product_session_test.cpp`.
Parallel hydration retirement and whole-process leak profiling are not covered
by that fixture.
