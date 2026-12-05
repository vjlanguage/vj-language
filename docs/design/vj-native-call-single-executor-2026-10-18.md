# Native call execution boundary

The retired scalar-leaf, linear-body, and linear-frame evaluators are absent from
`ComponentJobFrames`. Native direct and indirect calls use the shared frame owner;
machine calls use the admitted borrowed-call path and preserve the checked-frame
handoff. The frame owner keeps the caller cursor and budget through completion.

See [`ComponentJobFrames`](../../engine/cpp/include/vj/component_job_frames.hpp),
[call and budget fixtures](../../tests/doctest/engine/component_product_session_test.cpp),
and the [dated native-call audit](../plan/vj-final-goal-audit-2026-10-18-native-calls.md)
for the scoped producer qualification and remaining tier, fallback, and budget
limits. This record makes no current performance or whole-language acceptance
claim.
