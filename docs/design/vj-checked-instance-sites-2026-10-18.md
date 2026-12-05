# Checked instance use-site ownership

The current collector binds each `CheckedInstanceTypeView` to one retained
`CheckedTypedBody`. References use body-local expression indices; lookup checks
that the same body owns the index. Discovery publishes checked signatures and
declarations, and lowering snapshots retain the indexed map. See
`checked_instance_type_view.hpp`, `checked_execution_instances.hpp`, and
`checked_expression_cfg.hpp`.

The 2026-10-18 acceptance plan is historical. This checkout does not contain its
linked acquisition evidence, so its Fast/Safe, syntax-poisoning, and performance
claims are not current qualification results. Complete portable checked-body
transport remains a separate boundary.
