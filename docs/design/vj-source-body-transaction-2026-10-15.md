# Canonical source body publication transaction

`CheckedSourceProgram::publish_materialized_body_impl` validates and privately prepares a deferred body, relocated literals, captures, type roots, and snapshot before committing canonical publication under the source-owner lock. A failed allocation or structural check leaves the function lazy and retryable. Owner: [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp); focused failure/retry coverage: [`component_product_session_test.cpp`](../../tests/doctest/engine/component_product_session_test.cpp).

The former evidence directory is absent. The source and fixture establish the scoped publication contract, not the recorded Blog, artifact-startup, or full deferred-pipeline qualification.
