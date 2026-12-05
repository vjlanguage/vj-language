# Manifest-owned package resolution (2026-10-15)

The October migration proposal is historical. Its claim that ordinary C++
launches ignore declared dependencies and exports is superseded by the current
manifest resolver. The original acquisition named by the proposal is absent
from this checkout, so its baseline output and stale-artifact reproduction are
not independently verifiable here.

The current C++ resolver parses `vj.json` into compiler-owned values, resolves
declared dependency aliases through package exports, and bounds relative imports
to their owning package. The focused session tests cover manifest rejection,
declared and self imports, private helpers, symlink escape, nested packages,
standalone source roots, and concurrent lookups. See
[`package_manifest.hpp`](../../src/module/package_manifest.hpp),
[`package_resolver.cpp`](../../src/module/package_resolver.cpp), and
[`package_resolution_session_test.cpp`](../../tests/doctest/module/package_resolution_session_test.cpp).

The C++ checked-package manifest records reachable source and resolution inputs
for adjacent artifact admission; the semantic pack retains nearest-manifest and
declared-dependency identities. These source paths do not establish a general
multi-package execution-ownership contract or performance acceptance. See
[`main.cpp`](../../src/main.cpp) and
[`module_semantic_pack.cpp`](../../src/module/module_semantic_pack.cpp).
