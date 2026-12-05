# Source package compilation owner

<!-- VJ-DOC-SCOPE: current migration map; reviewed 2026-12-06 -->

`PackageCompilationSession` is attached by the ordinary CLI to the existing
`VJModuleLoader`. It indexes the discovered source modules, import edges,
declarations, and exports; semantic checking and executable-owner admission
still use loader-owned module analyzers. The session coordinates package-wide
type context, deferred-body completion, definition-owner publication, and
typed-product sealing. Its module and AST storage are loader-owned. This is a
source compilation seam, not a body-complete immutable execution image.

Current owners:

- `include/vj/package_compilation.hpp`
- `src/module/package_compilation.cpp`
- `src/main.cpp` (session creation, discovery and loader attachment)
- `src/module/module.cpp` (semantic import binding and owner admission)

Focused behavior checks:

- `scripts/checks/product/check_vj_source_package_authority.py`
- `scripts/checks/product/check_vj_package_cycle_rejection.sh`
- `tests/doctest/module/package_resolution_session_test.cpp`
- `tests/doctest/package/package_api_test.cpp`

The source graph is discovered before semantic admission; package sealing
rejects any retained dependency that is not a body-complete or authenticated
executable owner. The cycle gate verifies rejection before user-visible
effects. These checks do not establish one analyzer per package, one frozen
checked graph, broad source/image equivalence, or startup-performance parity.

The October 2026 timing files cited by the earlier design are unavailable in
this checkout. Their values and the design's proposed SCC scheduler,
session-owned AST arena, parallel checking, and frozen-image sequence are not
current implementation claims.
