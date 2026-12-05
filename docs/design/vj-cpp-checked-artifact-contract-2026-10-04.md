# C++ Checked Artifact Contract (2026-10-04)

Historical design and implementation record. Its opening status predates the
current artifact writer, reader, and execution path. Current architecture is
mapped in [VJ current architecture](vj-current-architecture-2026-11-09.md).

The current artifact boundary is implemented by
`engine/cpp/include/vj/checked_program_artifact.hpp`,
`checked_program_artifact_file.hpp`, `engine/cpp/src/cpp_product_artifact.cpp`,
and `cpp_product_artifact_reader.cpp`. The maintained product fixture is
`tests/doctest/engine/component_product_session_test.cpp`. Detailed wire and
acceptance history remains in the dated plan records and evidence snapshots;
the former 68 KB proposal repeated successive implementation checkpoints and
no longer defines current admission requirements.
