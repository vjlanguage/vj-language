# Historical C++ program-state layout record

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->

The October 2026 design proposed immutable `ProgramStateLayout` ownership with
per-instance `ProgramInstance` state. The complete API and implementation are
not present in the current C++ runtime; the reported negative performance
result remains historical and its startup acquisition is unavailable here.
Current product routing and execution ownership are mapped in the [current
architecture](vj-current-architecture-2026-11-09.md).
