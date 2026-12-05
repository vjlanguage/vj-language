# C++ host type publication owner

`CompilerHostTypeResolver` is a private semantic-analyzer helper used by
`CompilerHostDeclarationPublisher`. It keeps a descriptor-indexed `Type*` table
for the lifetime of one publication and resolves descriptors through the current
analyzer's `TypeContext`. The table is instance-local; the constructed types are
owned by the analyzer arena. Source-host publication still checks module type
availability and canonical nominal declarations before publishing a symbol.

The change is an intra-publication reuse boundary. It does not introduce a
session-wide type cache or remove per-module arenas and publication. Current source
and the original-checkpoint comparison recorded in this historical report do not
establish an overall startup or sustained throughput improvement.

The detailed 2026 acquisition files cited in the former report are unavailable in
this checkout. Its per-module timings, response counts, confidence intervals, and
build-gate totals therefore remain unverified historical measurements and are not
reproduced here.

Implementation: [`semantic_analyzer.cpp`](../../src/semantic/semantic_analyzer.cpp)
Tests: [`test_symbol_table.cpp`](../../tests/doctest/semantic/test_symbol_table.cpp)
