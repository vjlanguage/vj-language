# C++ checked-source semantic facts

<!-- VJ-DOC-SCOPE: dated owner map; October 2026 performance attribution is not retained as current evidence -->

The October 2026 inventory described replacing a generic-IR handoff. The current C++ product compiler receives a checked compilation graph and sealed `PackageTypedProduct`, lowers construction units to `CheckedSourceProgram`, and publishes checked program storage in [`cpp_product_compile.cpp`](../../engine/cpp/src/cpp_product_compile.cpp). The old phase timings and proposal status do not describe this current boundary.

The semantic checker publishes selected call targets and signatures as [`CheckedCallFact`](../../include/vj/checked_call_fact.hpp), and body expression, declaration, and pattern facts as [`CheckedBodyFact`](../../include/vj/checked_body_fact.hpp). Consumers retain source pointers for provenance in this migration boundary; this is not a whole-language immutability or performance claim.

Relevant source fixtures are [`type_checker_test.cpp`](../../tests/doctest/semantic/type_checker_test.cpp), [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp), and [`checked_component_program_test.cpp`](../../tests/doctest/engine/checked_component_program_test.cpp). The October acquisition files cited by the former report are absent; its timing and causal claims are not independently verified.
