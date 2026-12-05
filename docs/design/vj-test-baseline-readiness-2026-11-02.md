# Baseline readiness in component tests

Product session and runtime construction can schedule native baseline
publication asynchronously. `prepare_native_baseline` returns false with no
error while an existing background attempt owns publication; that result is
not evidence of a failed baseline. Immediate-success assertions therefore
depend on thread timing and have failed on valid ARM64 test runs.

Positive component-product test preconditions share a bounded readiness helper:
they retry pending publication until it succeeds, a diagnostic error appears,
or ten seconds elapse. A timeout fails with a diagnostic. Fault-injection,
retirement and negative checks retain their direct calls and exact assertions.
The helper does not change production tier scheduling or checked fallback.

The ARM64 failure and its source snapshot are retained under
`docs/plan/evidence/aarch64-linux-body-check-20261102-local/`. The fixture
owner is `await_test_baseline` in
`tests/doctest/engine/component_product_session_test.cpp`; it retries pending
publication for ten seconds and reports a timeout. This dated record does not
claim a current suite pass.
