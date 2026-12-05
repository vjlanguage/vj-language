# C++ checked array construction

Checked CFG lowering builds array literals from the admitted array layout and
checked element types. Fixed arrays must match their declared extent. Spread
operands are checked against the element type and lowered through array construct,
append or extend operations; typed empty arrays retain their element type from
semantic checking. See `checked_expression_cfg.hpp` around `EXPR_ARRAY`.

This source map establishes compiler lowering behavior, not broad application
transport or workload qualification. The 2026 record's statement that spread
construction was rejected is stale.
