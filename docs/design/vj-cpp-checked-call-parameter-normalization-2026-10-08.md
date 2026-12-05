# Checked call and formal parameter boundary

Semantic checking publishes `ASTCheckedFormal` records for functions and lambdas.
Each record carries a checked binding and type, with an optional alias for the
same storage slot. Calls publish receiver-first checked arguments and a receiver
parameter count. CFG lowering consumes normalized operands and rejects missing
records, inconsistent counts, or argument types that differ from the checked
signature. These shapes are defined in `include/vj/ast.hpp`, published in
`src/semantic/type_checker.cpp`, and consumed in
`engine/cpp/include/vj/checked_expression_cfg.hpp`.

`tests/ir/test_cpp_checked_type_graph.cpp::test_checked_instance_type_view`
exercises two concrete type views over one checked generic function and confirms
the lowered parameter type. It is a focused lowering test, not evidence of a
complete source/artifact receiver or generic-method product matrix.

Generic execution instances remain a distinct boundary. The test demonstrates
substitution of the tested formal binding and type view; it does not establish
all expression/local substitution, recursion, callable reachability, imported
nominal methods, artifact persistence, or performance behavior. The former v4
acquisition referenced by the historical proposal is not present here.
