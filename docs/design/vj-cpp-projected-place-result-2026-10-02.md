# C++ projected Place lowering result

`CheckedExpressionCfg` owns a transient `Place`: a mutable local/global root,
its checked type, and an ordered path of record fields or array indices. The
producer validates aggregate layouts and selected field types. Assignment and
array append use this path to read projections and write updated aggregates
back to the canonical slot. Record fields are constant indices; array index
expressions are lowered when the path is built.

For ordinary assignment, the producer lowers the target path, evaluates the
right-hand side, reloads parent projections, and commits the stored value from
leaf to root. Array append lowers its argument before loading the current root
and committing. Assignment returns the original expression value. These source
orders are visible in `checked_expression_cfg.hpp`; they do not establish
fixture coverage for side effects, rebinding, or suspension.

Compound assignment and increment/decrement also use `Place`, but load the
current projected value before computing and committing the update. Do not
extend the post-RHS canonical-root behavior of ordinary assignment to these
operations without a separate source and test review. `Place` construction is
also used to restrict projected mutation to checked mutable roots; this is a
compiler lowering structure, not an ownership-SSA representation.

The former five-configuration execution matrix, source-fixture counts,
sanitizer claims, and ARM64 comparison are not retained as reproducible
evidence: the linked acquisition directory is absent. The maintained test
tree does not contain the named 96-iteration projected-place fixture. Current
source ownership is `engine/cpp/include/vj/checked_expression_cfg.hpp`; this
mapping establishes implementation location, not the claimed workload or
cross-backend acceptance. No performance, failure-atomicity, pending-host-
suspension, or complete language-coverage result is established here.
