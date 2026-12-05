# `Option`/`Result` construction and matching (2026-08-31)

Historical owner map. Applied enum construction and pattern validation are implemented in `src/semantic/type_checker.cpp`; the native pipeline probes representation, invalid constructor returns, and invalid match payloads in `tests/doctest/codegen/native_pipeline_test.cpp`. The cited probes establish only those cases.
