# Product direction

<!-- VJ-DOC-SCOPE: current-product-policy; reviewed 2026-12-06 -->

VJ prioritizes backend services and automation that agents can understand,
change, verify, and deliver while remaining readable to people. Keep the
language core bounded; place workflow platforms and deployment products in
packages or independent projects behind public interfaces.

When product judgment is needed, identify the real task, decide whether the
change belongs in core or a package, and state its expected benefit, cost, and
evidence. This policy does not select an execution strategy or replace semantic
and compatibility checks. The static-checking boundary is defined by the
[validation timing decision](vj-semantic-validation-timing-decision-2026-09-27.md).
