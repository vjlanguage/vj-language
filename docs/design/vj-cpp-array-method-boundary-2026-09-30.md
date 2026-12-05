# Checked array append boundary

The semantic checker recognizes dynamic-array `append` as a checked intrinsic,
requires a mutable compatible receiver, and rejects fixed-length arrays. Checked
CFG lowering validates its receiver, argument and signature, builds an updated
array value and commits it through the receiver's checked Place. Component
execution routes the operation through the aggregate owner, with a separate
certificate for eligible local append sites.

Current owners are `type_checker.cpp`, `checked_expression_cfg.hpp`,
`component_aggregate_executor.hpp` and `checked_local_array_append.hpp`. The old
first-pass login failure and its application acceptance gaps are historical; this
page does not claim complete HTTP execution or performance qualification.
