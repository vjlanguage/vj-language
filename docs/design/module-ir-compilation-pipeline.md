# Module IR Compilation Pipeline

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-12-05 -->
> **Applicability:** Historical Stage 9 implementation snapshot; not current product or contributor guidance.

The detailed pipeline recorded here is retired as a current authority. The
selected product compiles through the checked frontend and C++ component path
in [`src/main.cpp`](../../src/main.cpp). The retained `IRBuilder` pipeline is
implemented in [`src/ir/ir_builder.cpp`](../../src/ir/ir_builder.cpp) and is
covered by its integration fixtures.

For current module/import ownership and contributor rules, see
[`module-ir-phase-contract.md`](module-ir-phase-contract.md). The release
contract check is `make check-release-module-import-docs`.
