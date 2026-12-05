# Checked Source Graph and Export Ownership

This 2026-10-03 record describes the checked-source ownership boundary. It does not establish a performance improvement or complete language acceptance.

## Current implementation

`CheckedCompilationGraph::admit` builds an admitted graph from checked semantic owners, validates canonical dependency owners and generations, and derives dependency-first initialization sessions. `CheckedSourceProgram::lower_admitted_graph` consumes the admitted graph for executable lowering. The graph retains source-loader path-keyed preparation; it is not a replacement for the complete compilation session.

Semantic checking constructs a checked export surface from the source AST and resolves named exports and re-exports before publication. Loader finalization transfers the checked table to the loaded module and treats repeated transfer as an already-finalized state. Contextual checking drops an `Unknown` inference placeholder before recording an executable conversion target.

Source owners: [CheckedCompilationGraph](../../include/vj/checked_compilation_graph.hpp), [checked export construction and transfer](../../src/module/module.cpp), and [contextual conversion checking](../../src/semantic/type_checker.cpp).

Maintained probes: [nominal ownership and graph admission](../../tests/doctest/engine/source_nominal_ownership_test.cpp), [checked public execution roots](../../tests/doctest/engine/component_product_session_test.cpp), and their build registrations in [build/tests/doctest.zig](../../build/tests/doctest.zig) and [build/runtime.zig](../../build/runtime.zig).

## Historical measurement status

The original report included five-policy comparisons, a retained native control, fixed-workload acceptance counts, and detailed runtime metrics. Its referenced raw acquisition directory is absent from this checkout. Those measurements, acceptance totals, build identities, and causal interpretations are therefore unverified historical claims and are not reproduced here. The surviving source and tests establish implementation boundaries, not benchmark outcomes.
