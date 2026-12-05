# Checked identifier definition ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-12-05 -->

Imported symbol declarations carry a borrowed `definition_owner` from the compilation session. Module binding and semantic checking consume that owner; current module-owner and import resolution live in [`module.cpp`](../../src/module/module.cpp) and [`package_compilation.cpp`](../../src/module/package_compilation.cpp). The current checked semantic and CFG path is mapped in the [architecture reference](vj-current-architecture-2026-11-09.md).

The October 2026 controlled comparison and five-strategy acceptance figures are historical. Their raw observations are unavailable in this checkout; they do not establish a current performance effect.
