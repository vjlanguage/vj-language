# Dependent generic call admission

The semantic checker binds generic parameters to declaration-owned variables
through `bind_function_parameter_variables`. `complete_generic_call` in
`src/semantic/type_checker.cpp` applies explicit and inferred bindings, expands
omitted defaults in declaration order using a prefix substitution, rejects unresolved
later variables and errors, then checks constraints after substituting the complete
argument environment. Candidate probing and selected call checking share this
completion routine.

`lambda_semantic_candidate_probe_instantiates_dependent_parameters` in
`tests/doctest/semantic/lambda_semantic_test.cpp` covers dependent bounds,
substituted defaults, same-spelling caller variables, cyclic defaults, and erroneous
constraints. `type_satisfies_constraint` rejects unsupported or erroneous
requirements. This is focused semantic evidence; imported declarations, source/build
product matrices, and execution or performance qualification are not established
by that fixture.
