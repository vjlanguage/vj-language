# Ignored `Result` diagnostic (2026-08-31)

Policy owner: `src/semantic/type_checker.cpp::type_check_expr_stmt` rejects a bare expression statement of canonical `Result<T, E>` with `Result value must be handled or explicitly discarded with \`let _ = ...\``. The paired positive and negative probes are `tests/misc/testStdResultIgnoredContract.vj` and `testStdResultIgnoredInvalid.vj`, registered in `tests/doctest/codegen/native_pipeline_test.cpp`. The checked cases do not define behavior for dynamically typed `any` values.
