# Contextual array literals in null coalescing

The semantic checker removes null from a nullable left operand and supplies that
array type as the expected type for the right fallback literal. This preserves
nested element types for expressions such as `rows ?? []`; dynamic non-array
operands follow the ordinary checker path. See `type_checker.cpp` around binary
expression checking.

The old createPage/application probe stopped later in login and did not establish
nullable-array execution or application readiness. Its linked evidence file is
absent. This record makes no application-performance claim.
